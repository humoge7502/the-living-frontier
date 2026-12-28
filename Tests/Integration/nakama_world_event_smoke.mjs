// THE LIVING FRONTIER - world-event scheduler persistence contract test.
//
// The world document (lf_save_world / lf_load_world) now carries an optional worldEvent snapshot:
// { kind: 'none'|'bloom'|'salvage', remaining: 0..3600, nextIn: 0..86400, nextIsSalvage: bool }.
// This suite verifies the wire contract and validation. It WRITES the world document (like the
// world smoke), so it must run against a fresh or disposable stack (CI runs it with --world on an
// ephemeral volume).
//
// Usage: node Tests/Integration/nakama_world_event_smoke.mjs [base_url] [server_key]

const BASE = process.argv[2] || 'http://127.0.0.1:7350';
const HOST_KEY = process.argv[3] || process.env.NAKAMA_SERVER_KEY || 'defaultkey';
const WS_URL = BASE.replace(/^http/, 'ws') + '/ws';

const results = [];
function check(name, passed, detail = '') {
  results.push([name, passed]);
  console.log(`${passed ? 'PASS' : 'FAIL'}  ${name}${detail ? ' - ' + detail : ''}`);
}
const hex = (n = 10) => Array.from({ length: n }, () => '0123456789abcdef'[Math.floor(Math.random() * 16)]).join('');

async function authenticate() {
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: {
      Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'),
      'Content-Type': 'application/json',
    },
    body: JSON.stringify({ email: 'world_main@livingfrontier.local', password: 'local-dev-password' }),
  });
  const body = await res.json();
  if (!body.token) throw new Error(`authentication failed: ${JSON.stringify(body)}`);
  return body.token;
}

class RpcClient {
  constructor(ws) { this.ws = ws; this.pending = new Map(); this.seq = 0; }
  static async connect(token) {
    return new Promise((resolve, reject) => {
      const ws = new WebSocket(`${WS_URL}?token=${encodeURIComponent(token)}&format=json`);
      const client = new RpcClient(ws);
      ws.onmessage = (ev) => client._onMessage(ev);
      ws.onerror = () => reject(new Error('websocket error'));
      ws.onopen = () => resolve(client);
      setTimeout(() => reject(new Error('websocket connect timeout')), 10000);
    });
  }
  _onMessage(ev) {
    let msg;
    try { msg = JSON.parse(ev.data); } catch { return; }
    if (msg.cid && this.pending.has(msg.cid)) {
      const { resolve, timer } = this.pending.get(msg.cid);
      clearTimeout(timer);
      this.pending.delete(msg.cid);
      if (msg.error) { resolve({ transportError: msg.error }); return; }
      let payload = msg.rpc?.payload ?? '{}';
      if (typeof payload === 'string') { try { payload = JSON.parse(payload); } catch { /* leave */ } }
      resolve(payload);
    }
  }
  call(id, payload) {
    const cid = `c${++this.seq}`;
    return new Promise((resolve) => {
      const timer = setTimeout(() => { this.pending.delete(cid); resolve({ transportError: 'timeout' }); }, 15000);
      this.pending.set(cid, { resolve, timer });
      this.ws.send(JSON.stringify({ cid, rpc: { id, payload: JSON.stringify(payload) } }));
    });
  }
  close() { try { this.ws.close(); } catch { /* ignore */ } }
}

function finish() {
  const failed = results.filter(([, ok]) => !ok).length;
  console.log(`\nSUMMARY: ${results.length - failed} passed, ${failed} failed`);
  process.exit(failed ? 1 : 0);
}

const NONE = { kind: 'none', remaining: 0, nextIn: 0, nextIsSalvage: false };

async function main() {
  let client;
  try {
    client = await RpcClient.connect(await authenticate());
    check('authenticate as the world-server account', true);
  } catch (e) {
    check('authenticate as the world-server account', false, e.message);
    return finish();
  }

  let seq = 0;
  const save = async (worldEvent, extra = {}) => {
    const payload = { idempotencyKey: 'wv-' + hex(16), seq: seq + 1, structures: [], settlements: [], ...extra };
    if (worldEvent !== undefined) payload.worldEvent = worldEvent;
    const out = await client.call('lf_save_world', payload);
    if (out?.ok === true) seq += 1;
    return out;
  };
  const load = () => client.call('lf_load_world', {});

  const first = await load();
  seq = typeof first?.seq === 'number' ? first.seq : 0;
  check('a fresh/empty world reports the default event state (none)',
    first?.ok === true && first?.worldEvent?.kind === 'none', JSON.stringify(first?.worldEvent));

  const bloom = { kind: 'bloom', remaining: 30, nextIn: 0, nextIsSalvage: true };
  const s1 = await save(bloom);
  const l1 = await load();
  check('a running Aether Bloom snapshot saves and round-trips',
    s1?.ok === true && l1?.worldEvent?.kind === 'bloom' && l1.worldEvent.remaining === 30 &&
      l1.worldEvent.nextIn === 0 && l1.worldEvent.nextIsSalvage === true,
    JSON.stringify(l1?.worldEvent));
  check('world structures/settlements are still accepted alongside the event snapshot',
    Array.isArray(l1?.structures) && l1.structures.length === 0 && Array.isArray(l1?.settlements), 'ok');

  const salvage = { kind: 'salvage', remaining: 12.5, nextIn: 0, nextIsSalvage: false };
  const s2 = await save(salvage);
  const l2 = await load();
  check('a running Salvage Rush snapshot with fractional remaining round-trips',
    s2?.ok === true && l2?.worldEvent?.kind === 'salvage' && l2.worldEvent.remaining === 12.5,
    JSON.stringify(l2?.worldEvent));

  const idle = { kind: 'none', remaining: 0, nextIn: 77, nextIsSalvage: true };
  const s3 = await save(idle);
  const l3 = await load();
  check('the idle schedule (next event countdown + type) round-trips',
    s3?.ok === true && l3?.worldEvent?.kind === 'none' && l3.worldEvent.nextIn === 77 && l3.worldEvent.nextIsSalvage === true,
    JSON.stringify(l3?.worldEvent));

  const before = await load();
  const badKind = await save({ ...NONE, kind: 'meteor' });
  check('an unknown event kind is rejected', badKind?.ok === false && badKind?.error === 'invalid_world_event_kind', JSON.stringify(badKind));
  const badRemaining = await save({ kind: 'bloom', remaining: 4000, nextIn: 0, nextIsSalvage: false });
  check('remaining > 3600 is rejected', badRemaining?.ok === false && badRemaining?.error === 'invalid_world_event_remaining', JSON.stringify(badRemaining));
  const badNext = await save({ kind: 'none', remaining: 0, nextIn: 90000, nextIsSalvage: false });
  check('nextIn > 86400 is rejected', badNext?.ok === false && badNext?.error === 'invalid_world_event_next_in', JSON.stringify(badNext));
  const badType = await save({ ...NONE, nextIsSalvage: 'yes' });
  check('a non-boolean nextIsSalvage is rejected', badType?.ok === false && badType?.error === 'invalid_world_event_next_is_salvage', JSON.stringify(badType));
  const badShape = await save('bloom');
  check('a non-object worldEvent is rejected', badShape?.ok === false && badShape?.error === 'invalid_world_event', JSON.stringify(badShape));
  const afterBad = await load();
  const sameEvent = (a, b) => a && b && a.kind === b.kind && a.remaining === b.remaining &&
    a.nextIn === b.nextIn && a.nextIsSalvage === b.nextIsSalvage;
  check('the stored world document is unchanged after the rejected saves',
    afterBad?.seq === before?.seq && sameEvent(afterBad?.worldEvent, before?.worldEvent),
    `seq ${before?.seq} -> ${afterBad?.seq}`);

  // Legacy document: a save without worldEvent is accepted and normalises to the default.
  const legacy = await save(undefined);
  const afterLegacy = await load();
  check('a save without worldEvent is accepted and stores the default (none)',
    legacy?.ok === true && afterLegacy?.worldEvent?.kind === 'none' && afterLegacy.worldEvent.remaining === 0 && afterLegacy.worldEvent.nextIn === 0,
    JSON.stringify(afterLegacy?.worldEvent));

  // Optional fields default when only kind is supplied.
  const partial = await save({ kind: 'bloom', remaining: 10 });
  const afterPartial = await load();
  check('partial worldEvent fields default (nextIn 0, nextIsSalvage false)',
    partial?.ok === true && afterPartial?.worldEvent?.kind === 'bloom' && afterPartial.worldEvent.nextIn === 0 && afterPartial.worldEvent.nextIsSalvage === false,
    JSON.stringify(afterPartial?.worldEvent));

  const unauth = await fetch(`${BASE}/v2/rpc/lf_load_world`, { method: 'POST', body: '{}' });
  check('world RPCs still require authentication over HTTP (401)', unauth.status === 401, `status ${unauth.status}`);

  client.close();
  finish();
}

main().catch((e) => {
  check('unexpected exception', false, e?.stack || String(e));
  finish();
});
