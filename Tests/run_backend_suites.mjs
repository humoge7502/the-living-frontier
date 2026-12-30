#!/usr/bin/env node
// THE LIVING FRONTIER - backend suite runner (one command for all Node backend tests).
//
// Usage:
//   node Tests/run_backend_suites.mjs                       # safe on a shared dev stack
//   node Tests/run_backend_suites.mjs --world               # also run the world suite (fresh stack)
//   node Tests/run_backend_suites.mjs --world http://127.0.0.1:17350 defaultkey
//
// Without --world the runner executes the suites that only create throwaway accounts and their
// own characters:
//   Integration/nakama_persistence_smoke.mjs    (21 checks)
//   Integration/nakama_economy_smoke.mjs        (18 checks)
//   Integration/nakama_trade_smoke.mjs          (56 checks)
//   Integration/nakama_market_smoke.mjs         (61 checks)  Frontier Exchange listings + economy rate limit
//   Integration/nakama_guild_smoke.mjs          (53 checks)  Frontier Guilds (create/join/leave/kick/info/list)
//   Integration/nakama_characters_smoke.mjs     (22 checks)
//   Integration/nakama_missions_smoke.mjs        (11 checks)
//   Security/nakama_authorization_probe.mjs     (22 checks)
// The world suite (Tests/Integration/nakama_world_smoke.mjs) asserts that the world document
// starts absent and rewrites it, so it is opt-in (--world). Run it against a fresh stack
// (CI does: the compose stack is disposable there) or after backing up lf_world.
// --world also adds Integration/nakama_world_event_smoke.mjs (the world-event scheduler snapshot
// contract); it rewrites the world document too, so it runs only on a fresh/disposable stack and
// after the world smoke.
// --world also adds Integration/nakama_chat_smoke.mjs (the persistent chat archive contract),
// which writes the bounded chat archive; kept out of the default dev-stack run for the same reason.
//
// Any remaining arguments are passed through to every suite: [base_url] [server_key].
// Exit code 0 only if every suite exits 0.

import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const here = path.dirname(fileURLToPath(import.meta.url));

const rawArgs = process.argv.slice(2);
const includeWorld = rawArgs.includes('--world');
const passthrough = rawArgs.filter((a) => a !== '--world');

const suites = [
  ['integration', 'Integration/nakama_persistence_smoke.mjs'],
  ['integration', 'Integration/nakama_economy_smoke.mjs'],
  ['integration', 'Integration/nakama_trade_smoke.mjs'],
  ['integration', 'Integration/nakama_market_smoke.mjs'],
  ['integration', 'Integration/nakama_guild_smoke.mjs'],
  ['integration', 'Integration/nakama_characters_smoke.mjs'],
  ['integration', 'Integration/nakama_missions_smoke.mjs'],
];
if (includeWorld) {
  suites.push(['integration', 'Integration/nakama_world_smoke.mjs']);
  suites.push(['integration', 'Integration/nakama_world_event_smoke.mjs']);
  suites.push(['integration', 'Integration/nakama_chat_smoke.mjs']);
}
suites.push(['security', 'Security/nakama_authorization_probe.mjs']);

console.log(`== Backend suites: ${suites.length} file(s)${includeWorld ? ' (world suite included)' : ''} ==`);

const results = [];
for (const [group, rel] of suites) {
  const started = Date.now();
  console.log(`\n=== ${group}: ${rel} ===`);
  const run = spawnSync(process.execPath, [path.join(here, rel), ...passthrough], { stdio: 'inherit' });
  const elapsed = ((Date.now() - started) / 1000).toFixed(1);
  const ok = run.status === 0;
  results.push({ rel, ok, status: run.status, elapsed });
  console.log(`=== ${rel}: ${ok ? 'PASS' : 'FAIL'} (${elapsed}s) ===`);
}

console.log('\n== Backend suite summary ==');
for (const r of results) {
  console.log(`  ${r.ok ? 'PASS' : 'FAIL'}  ${r.rel}  (${r.elapsed}s)`);
}
const failed = results.filter((r) => !r.ok).length;
console.log(`\nTOTAL: ${results.length - failed} suite(s) passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
