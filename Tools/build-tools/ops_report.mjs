#!/usr/bin/env node
// THE LIVING FRONTIER - read-only operations / economy / chat audit report.
//
// Prints a markdown snapshot from the local PostgreSQL (Nakama storage) for operators and
// moderators: character balances, trade status, accepted-trade outliers, credit transfers,
// audit-log activity, the chat archive, and a few heuristic risk flags. It is READ-ONLY (only
// SELECT statements) and is a review aid, not an anti-cheat verdict.
//
// Usage:
//   node Tools/build-tools/ops_report.mjs [--limit N] [--out file.md]
//
// Requires the docker compose stack from the repository root (postgres service, user
// livingfrontier, database nakama - the dev defaults). Override with env:
//   LF_OPS_PG_SERVICE, LF_OPS_PG_USER, LF_OPS_PG_DB
//
// Thresholds for the review flags can be overridden with env:
//   LF_OPS_HIGH_CREDITS (default 1000000), LF_OPS_HIGH_TRADE (default 50000),
//   LF_OPS_HIGH_TRANSFER (default 100000), LF_OPS_PENDING_TRADE (default 100000).

import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import path from 'node:path';
import fs from 'node:fs';

const here = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(here, '..', '..');

const argv = process.argv.slice(2);
let limit = 15;
let outFile = '';
for (let i = 0; i < argv.length; i++) {
  if (argv[i] === '--limit') limit = Math.max(1, Math.min(100, parseInt(argv[++i], 10) || 15));
  else if (argv[i] === '--out') outFile = argv[++i] || '';
  else if (argv[i] === '--help' || argv[i] === '-h') { console.log('Usage: node Tools/build-tools/ops_report.mjs [--limit N] [--out file.md]'); process.exit(0); }
  else { console.error(`Unknown argument: ${argv[i]}`); process.exit(2); }
}

const PG_SERVICE = process.env.LF_OPS_PG_SERVICE || 'postgres';
const PG_USER = process.env.LF_OPS_PG_USER || 'livingfrontier';
const PG_DB = process.env.LF_OPS_PG_DB || 'nakama';

const HIGH_CREDITS = parseInt(process.env.LF_OPS_HIGH_CREDITS || '1000000', 10);
const HIGH_TRADE = parseInt(process.env.LF_OPS_HIGH_TRADE || '50000', 10);
const HIGH_TRANSFER = parseInt(process.env.LF_OPS_HIGH_TRANSFER || '100000', 10);
const HIGH_PENDING = parseInt(process.env.LF_OPS_HIGH_PENDING || '100000', 10);
const HIGH_LISTING = parseInt(process.env.LF_OPS_HIGH_LISTING || '50000', 10);

function sql(query) {
  const result = spawnSync('docker', ['compose', 'exec', '-T', PG_SERVICE, 'psql', '-U', PG_USER, '-d', PG_DB, '-t', '-A', '-c', query], {
    cwd: repoRoot,
    encoding: 'utf8',
  });
  if (result.error) throw new Error(`could not run docker: ${result.error.message}`);
  if (result.status !== 0) throw new Error(`psql failed (exit ${result.status}): ${String(result.stderr || '').trim()}`);
  return String(result.stdout || '').trim();
}

/** Runs a query whose text is a single json_agg(...) expression and parses the JSON. */
function sqlJson(query) {
  const text = sql(query);
  if (!text) return [];
  try {
    const parsed = JSON.parse(text);
    return Array.isArray(parsed) ? parsed : [parsed];
  } catch (e) {
    throw new Error(`could not parse JSON from psql: ${e.message} (head: ${text.slice(0, 120)})`);
  }
}

/** Quotes a string literal for SQL (the report only ever passes numbers, but keep it explicit). */
const num = (v, fallback = 0) => (Number.isFinite(Number(v)) ? Number(v) : fallback);
const fmt = (n) => Number(n).toLocaleString('en-US');
const esc = (s) => String(s ?? '').replace(/\|/g, '\\|').replace(/\r?\n/g, ' ');

function table(headers, rows) {
  const lines = [];
  lines.push('| ' + headers.join(' | ') + ' |');
  lines.push('|' + headers.map(() => '---').join('|') + '|');
  for (const r of rows) lines.push('| ' + r.map(esc).join(' | ') + ' |');
  return lines.join('\n');
}

try {
  const now = new Date().toISOString();
  const L = [];
  L.push(`# Living Frontier - operations audit report`);
  L.push('');
  L.push(`Generated: ${now} (read-only; heuristics are review hints, not proof of abuse)`);
  L.push('');

  // --- Overview -------------------------------------------------------------
  const overview = sqlJson(`SELECT json_agg(t) FROM (
    SELECT
      (SELECT count(*)::int FROM storage WHERE collection='lf_character') AS characters,
      (SELECT count(*)::int FROM storage WHERE collection='lf_trade') AS trades,
      (SELECT count(*)::int FROM storage WHERE collection='lf_transfer') AS transfers,
      (SELECT count(*)::int FROM storage WHERE collection='lf_world' AND key='world_main') AS world_docs,
      (SELECT count(*)::int FROM storage WHERE collection='lf_chat' AND key='chat_main') AS chat_docs,
      (SELECT count(*)::int FROM storage WHERE collection='lf_market') AS market_listings,
      (SELECT count(*)::int FROM lf_audit_log) AS audit_rows
  ) t;`)[0] || {};
  L.push('## Overview');
  L.push('');
  L.push(table(['Store', 'Rows'], [
    ['characters (lf_character)', fmt(num(overview.characters))],
    ['trades (lf_trade)', fmt(num(overview.trades))],
    ['credit transfers (lf_transfer)', fmt(num(overview.transfers))],
    ['world documents (lf_world/world_main)', fmt(num(overview.world_docs))],
    ['chat archive (lf_chat/chat_main)', fmt(num(overview.chat_docs))],
    ['market listings (lf_market)', fmt(num(overview.market_listings))],
    ['audit log rows (lf_audit_log)', fmt(num(overview.audit_rows))],
  ]));
  L.push('');

  // --- Top balances ---------------------------------------------------------
  const top = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT key AS character_id, value->>'name' AS name, (value->>'level')::int AS level,
           (value->>'credits')::bigint AS credits, (value->>'seq')::int AS seq,
           coalesce(jsonb_array_length(value->'missions'),0) AS missions
    FROM storage WHERE collection='lf_character'
    ORDER BY (value->>'credits')::bigint DESC NULLS LAST, key LIMIT ${limit}
  ) t;`);
  L.push(`## Highest credit balances (top ${limit})`);
  L.push('');
  L.push(table(['Character', 'Name', 'Level', 'Credits', 'Seq', 'Missions'], top.map((c) => [
    c.character_id, c.name, c.level, fmt(num(c.credits)), c.seq, c.missions,
  ])));
  L.push('');

  // --- Trades ---------------------------------------------------------------
  const statuses = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT coalesce(value->>'status','(none)') AS status, count(*)::int AS n,
           coalesce(sum((value->>'giveCredits')::bigint),0)::bigint AS sum_give,
           coalesce(sum((value->>'requestCredits')::bigint),0)::bigint AS sum_request
    FROM storage WHERE collection='lf_trade' GROUP BY 1 ORDER BY n DESC
  ) t;`);
  L.push('## Trades by status');
  L.push('');
  L.push(table(['Status', 'Count', 'Sum giveCredits', 'Sum requestCredits'], statuses.map((s) => [
    s.status, fmt(num(s.n)), fmt(num(s.sum_give)), fmt(num(s.sum_request)),
  ])));
  L.push('');

  const bigTrades = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT value->>'tradeId' AS trade_id, value->>'fromCharacterId' AS from_char, value->>'toCharacterId' AS to_char,
           (value->>'giveCredits')::bigint AS give, (value->>'requestCredits')::bigint AS request,
           (value->>'closedAt')::bigint AS closed_at
    FROM storage WHERE collection='lf_trade' AND value->>'status'='accepted'
    ORDER BY greatest((value->>'giveCredits')::bigint, (value->>'requestCredits')::bigint) DESC NULLS LAST
    LIMIT ${limit}
  ) t;`);
  L.push(`## Largest accepted trades (top ${limit})`);
  L.push('');
  L.push(table(['Trade', 'From', 'To', 'Give', 'Request', 'Closed at (epoch)'], bigTrades.map((t) => [
    t.trade_id, t.from_char, t.to_char, fmt(num(t.give)), fmt(num(t.request)), t.closed_at,
  ])));
  L.push('');

  // --- Transfers ------------------------------------------------------------
  const xfers = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT key, value->>'from' AS from_char, value->>'to' AS to_char, (value->>'amount')::bigint AS amount, (value->>'at')::bigint AS at
    FROM storage WHERE collection='lf_transfer'
    ORDER BY (value->>'amount')::bigint DESC NULLS LAST LIMIT ${limit}
  ) t;`);
  L.push(`## Largest same-account credit transfers (top ${limit})`);
  L.push('');
  L.push(table(['Key', 'From', 'To', 'Amount', 'At (epoch)'], xfers.map((x) => [
    x.key, x.from_char, x.to_char, fmt(num(x.amount)), x.at,
  ])));
  L.push('');

  // --- Audit log ------------------------------------------------------------
  const actions = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT action, count(*)::int AS n FROM lf_audit_log GROUP BY action ORDER BY n DESC LIMIT 12
  ) t;`);
  L.push('## Audit log - top actions');
  L.push('');
  L.push(table(['Action', 'Count'], actions.map((a) => [a.action, fmt(num(a.n))])));
  L.push('');
  const recentAudit = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT action, character_id, seq, to_char(created_at,'YYYY-MM-DD HH24:MI:SS') AS at
    FROM lf_audit_log ORDER BY id DESC LIMIT ${limit}
  ) t;`);
  L.push(`## Audit log - most recent ${limit}`);
  L.push('');
  L.push(table(['At (UTC)', 'Action', 'Character', 'Seq'], recentAudit.map((a) => [a.at, a.action, a.character_id, a.seq])));
  L.push('');

  // --- Chat archive ---------------------------------------------------------
  const chatMeta = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT (value->>'seq')::int AS seq, jsonb_array_length(coalesce(value->'messages','[]'::jsonb)) AS messages
    FROM storage WHERE collection='lf_chat' AND key='chat_main'
  ) t;`)[0] || null;
  const chatRows = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT (m->>'seq')::int AS seq, m->>'speaker' AS speaker, m->>'text' AS text, (m->>'at')::bigint AS at
    FROM storage, jsonb_array_elements(value->'messages') m
    WHERE collection='lf_chat' AND key='chat_main'
    ORDER BY (m->>'seq')::int DESC LIMIT ${limit}
  ) t;`);
  L.push('## Chat archive (newest first)');
  L.push('');
  if (chatMeta) L.push(`Archive seq ${num(chatMeta.seq)}, ${fmt(num(chatMeta.messages))} stored message(s) (newest 200 kept).`);
  else L.push('No chat archive record yet.');
  L.push('');
  if (chatRows.length) {
    L.push(table(['Seq', 'Speaker', 'Text', 'At (epoch)'], chatRows.map((m) => [m.seq, m.speaker, m.text, m.at])));
  }
  L.push('');

  // --- Frontier Exchange market (2026-12-30) --------------------------------
  const marketStatus = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT coalesce(value->>'status','(none)') AS status, count(*)::int AS n,
           coalesce(sum((value->>'price')::bigint),0)::bigint AS sum_price,
           coalesce(sum((value->>'count')::bigint),0)::bigint AS sum_count
    FROM storage WHERE collection='lf_market' GROUP BY 1 ORDER BY n DESC
  ) t;`);
  L.push('## Frontier Exchange market - listings by status');
  L.push('');
  L.push(table(['Status', 'Count', 'Sum price', 'Sum item count'], marketStatus.map((s) => [
    s.status, fmt(num(s.n)), fmt(num(s.sum_price)), fmt(num(s.sum_count)),
  ])));
  L.push('');
  const openListings = sqlJson(`SELECT coalesce(json_agg(t),'[]'::json) FROM (
    SELECT value->>'listingId' AS listing_id, value->>'itemId' AS item_id,
           (value->>'count')::int AS count, (value->>'price')::bigint AS price,
           value->>'sellerCharacterId' AS seller_char, (value->>'createdAt')::bigint AS created_at
    FROM storage WHERE collection='lf_market' AND value->>'status'='open'
    ORDER BY (value->>'price')::bigint DESC NULLS LAST, listing_id LIMIT ${limit}
  ) t;`);
  L.push(`## Open listings, highest price first (top ${limit})`);
  L.push('');
  if (openListings.length) {
    L.push(table(['Listing', 'Item', 'Count', 'Price', 'Seller character', 'Created (epoch)'], openListings.map((m) => [
      m.listing_id, m.item_id, fmt(num(m.count)), fmt(num(m.price)), m.seller_char, m.created_at,
    ])));
  } else {
    L.push('No open listings.');
  }
  L.push('');

  // --- Heuristic flags ------------------------------------------------------
  const flags = sqlJson(`SELECT json_agg(t) FROM (
    SELECT
      (SELECT count(*)::int FROM storage WHERE collection='lf_character' AND (value->>'credits')::bigint >= ${HIGH_CREDITS}) AS high_credit_chars,
      (SELECT count(*)::int FROM storage WHERE collection='lf_trade' AND value->>'status'='accepted' AND greatest((value->>'giveCredits')::bigint,(value->>'requestCredits')::bigint) >= ${HIGH_TRADE}) AS large_accepted_trades,
      (SELECT count(*)::int FROM storage WHERE collection='lf_trade' AND value->>'status'='pending' AND greatest((value->>'giveCredits')::bigint,(value->>'requestCredits')::bigint) >= ${HIGH_PENDING}) AS large_pending_trades,
      (SELECT count(*)::int FROM storage WHERE collection='lf_transfer' AND (value->>'amount')::bigint >= ${HIGH_TRANSFER}) AS large_transfers,
      (SELECT count(*)::int FROM storage WHERE collection='lf_market' AND value->>'status'='open' AND (value->>'price')::bigint >= ${HIGH_LISTING}) AS large_open_listings
  ) t;`)[0] || {};
  L.push('## Heuristic review flags (thresholds via env)');
  L.push('');
  L.push(table(['Flag', 'Threshold', 'Count'], [
    ['characters with credits >=', fmt(HIGH_CREDITS), fmt(num(flags.high_credit_chars))],
    ['accepted trades with give/request >=', fmt(HIGH_TRADE), fmt(num(flags.large_accepted_trades))],
    ['pending trades with give/request >=', fmt(HIGH_PENDING), fmt(num(flags.large_pending_trades))],
    ['transfers with amount >=', fmt(HIGH_TRANSFER), fmt(num(flags.large_transfers))],
    ['open market listings with price >=', fmt(HIGH_LISTING), fmt(num(flags.large_open_listings))],
  ]));
  L.push('');
  L.push('Flags are simple thresholds over stored values; they say "look at this", not "cheating".');
  L.push('');

  const text = L.join('\n');
  if (outFile) {
    fs.writeFileSync(outFile, text + '\n', 'utf8');
    console.log(`Report written to ${outFile}`);
  } else {
    console.log(text);
  }
} catch (e) {
  console.error(`ops_report failed: ${e.message}`);
  process.exit(1);
}
