// THE LIVING FRONTIER - Nakama persistence integration test.
//
// Drives the persistence RPCs over the realtime WebSocket, which is the same transport the
// Unreal client uses (the HTTP /v2/rpc/{id} gateway path returns "RPC ID must be set" in the
// pinned 3.24.0 container; see Documentation/AUDITS for that finding).
//
// Verifies, against the live dev stack:
//   1. authentication
//   2. module health
//   3. first save applies
//   4. load returns exactly what was written
//   5. replayed idempotency key is NOT applied twice (duplication guard)
//   6. a newer sequence applies (forward progress still works)
//   7. a stale sequence is rejected (rollback guard)
//   8. hostile payloads are rejected before storage
//   9. stored state is untouched after the hostile attempts
//  10. the discovery journal round-trips (surveyed sites survive a save/load)
//  11. hostile discovery payloads are rejected before storage
//
// Usage: node Tests/Integration/nakama_persistence_smoke.mjs [base_url] [server_key]
// Exit 0 = all checks passed.

const BASE = process.argv[2] || 'http://127.0.0.1:7350';
const HOST_KEY = process.argv[3] || process.env.NAKAMA_SERVER_KEY || 'defaultkey';
const WS_URL = BASE.replace(/^http/, 'ws') + '/ws';

const results = [];
function check(name, passed, detail = '') {
  results.push([name, passed]);
  console.log(`${passed ? 'PASS' : 'FAIL'}  ${name}${detail ? ' — ' + detail : ''}`);
}

const hex = (n = 10) => Array.from({ length: n }, () => '0123456789abcdef'[Math.floor(Math.random() * 16)]).join('');

async function authenticate() {
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: {
      Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'),
      'Content-Type': 'application/json',
    },
    body: JSON.stringify({ email: `persist-${hex(12)}@livingfrontier.local`, password: 'persistence-smoke-password' }),
  });
  const body = await res.json();
  if (!body.token) throw new Error(`authentication failed: ${JSON.stringify(body)}`);
  return body.token;
}

/** Minimal request/response client over the realtime socket. */
class RpcClient {
  constructor(ws) {
    this.ws = ws;
    this.pending = new Map();
    this.seq = 0;
  }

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
    try {
      msg = JSON.parse(ev.data);
    } catch {
      return;
    }
    if (msg.cid && this.pending.has(msg.cid)) {
      const { resolve, timer } = this.pending.get(msg.cid);
      clearTimeout(timer);
      this.pending.delete(msg.cid);
      if (msg.error) {
        resolve({ transportError: msg.error });
      } else {
        // RPC payloads come back as a JSON string.
        let payload = msg.rpc?.payload ?? '{}';
        if (typeof payload === 'string') {
          try {
            payload = JSON.parse(payload);
          } catch {
            /* leave as string */
          }
        }
        resolve(payload);
      }
    }
  }

  call(id, payload) {
    const cid = `c${++this.seq}`;
    return new Promise((resolve) => {
      const timer = setTimeout(() => {
        this.pending.delete(cid);
        resolve({ transportError: 'timeout' });
      }, 15000);
      this.pending.set(cid, { resolve, timer });
      this.ws.send(JSON.stringify({ cid, rpc: { id, payload: JSON.stringify(payload) } }));
    });
  }

  close() {
    try {
      this.ws.close();
    } catch {
      /* ignore */
    }
  }
}

function baseDocument(characterId) {
  return {
    characterId,
    idempotencyKey: 'key-' + hex(12),
    seq: 1,
    name: 'Pathfinder',
    level: 1,
    xp: 0,
    hasScanner: false,
    position: { x: 100.0, y: -220.5, z: 96.0 },
    inventory: [{ id: 'FerriteShard', count: 3 }],
  };
}

async function main() {
  let token;
  try {
    token = await authenticate();
    check('authenticate', true);
  } catch (e) {
    check('authenticate', false, e.message);
    return finish();
  }

  const client = await RpcClient.connect(token);

  const health = await client.call('lf_health', {});
  check('lf_health reports ready', health?.ok === true && health?.module === 'livingfrontier-persistence', JSON.stringify(health));

  const charId = 'char_' + hex(10);
  const doc = baseDocument(charId);

  const first = await client.call('lf_save_character', doc);
  check('first save applied', first?.ok === true && first?.applied === true, JSON.stringify(first));

  const loaded = await client.call('lf_load_character', { characterId: charId });
  const got = loaded?.character || {};
  check(
    'load returns the persisted document',
    loaded?.found === true &&
      got.seq === 1 &&
      got.name === 'Pathfinder' &&
      Array.isArray(got.inventory) &&
      got.inventory.length === 1 &&
      got.inventory[0].id === 'FerriteShard' &&
      got.inventory[0].count === 3 &&
      got.position?.z === 96.0,
    JSON.stringify(got).slice(0, 200),
  );

  // A document written without a `discoveries` field must still load as an array, so an older
  // save (written before the field existed) does not make the client's journal parser fail.
  check(
    'absent discovery field loads as an empty journal',
    Array.isArray(got.discoveries) && got.discoveries.length === 0,
    JSON.stringify(got.discoveries),
  );

  const replay = await client.call('lf_save_character', doc);
  check(
    'replayed idempotency key is not re-applied',
    replay?.ok === true && replay?.applied === false && replay?.duplicate === true,
    JSON.stringify(replay),
  );

  const forward = { ...doc, idempotencyKey: 'key-' + hex(12), seq: 2, hasScanner: true, inventory: [{ id: 'FerriteShard', count: 0 }] };
  const applied = await client.call('lf_save_character', forward);
  check('newer sequence applies', applied?.ok === true && applied?.applied === true, JSON.stringify(applied));

  // Discovery journal round-trip: this is the persistence half of the survey/discovery loop.
  const surveyed = ['Site_Basin_Anomaly', 'Site_Ruin_Spire', 'Site_Crystal_Field'];
  const withDiscoveries = {
    // Build from `forward` (seq 2), not `doc` (seq 1): `doc` still has hasScanner=false, and
    // writing it here would silently revert the scanner flag the previous step established.
    ...forward,
    idempotencyKey: 'key-' + hex(12),
    seq: 3,
    discoveries: surveyed,
  };
  const journalSaved = await client.call('lf_save_character', withDiscoveries);
  check('discovery journal saves', journalSaved?.ok === true && journalSaved?.applied === true, JSON.stringify(journalSaved));

  const journalLoaded = await client.call('lf_load_character', { characterId: charId });
  const gotJournal = journalLoaded?.character?.discoveries;
  check(
    'discovery journal round-trips in order',
    Array.isArray(gotJournal) && gotJournal.length === 3 && gotJournal.join(',') === surveyed.join(','),
    JSON.stringify(gotJournal),
  );

  const stale = { ...doc, idempotencyKey: 'key-' + hex(12), seq: 1 };
  const rejected = await client.call('lf_save_character', stale);
  check(
    'stale sequence rejected',
    rejected?.ok === false && rejected?.error === 'stale_sequence',
    JSON.stringify(rejected),
  );

  const hostile = {
    'negative item count': { ...doc, idempotencyKey: 'k' + hex(8), seq: 99, inventory: [{ id: 'FerriteShard', count: -5 }] },
    'duplicate item id': { ...doc, idempotencyKey: 'k' + hex(8), seq: 99, inventory: [{ id: 'A', count: 1 }, { id: 'A', count: 2 }] },
    'position out of bounds': { ...doc, idempotencyKey: 'k' + hex(8), seq: 99, position: { x: 9e9, y: 0, z: 0 } },
    'path traversal character id': { ...doc, characterId: '../../etc/passwd', idempotencyKey: 'k' + hex(8), seq: 99 },
    'oversized level': { ...doc, idempotencyKey: 'k' + hex(8), seq: 99, level: 99999 },
    'malformed inventory type': { ...doc, idempotencyKey: 'k' + hex(8), seq: 99, inventory: 'not-an-array' },
    'malformed discoveries type': { ...doc, idempotencyKey: 'k' + hex(8), seq: 99, discoveries: 'not-an-array' },
    'duplicate discovery id': { ...doc, idempotencyKey: 'k' + hex(8), seq: 99, discoveries: ['Site_A', 'Site_A'] },
    'discovery id with path characters': { ...doc, idempotencyKey: 'k' + hex(8), seq: 99, discoveries: ['../../etc'] },
    'oversized discovery journal': {
      ...doc,
      idempotencyKey: 'k' + hex(8),
      seq: 99,
      discoveries: Array.from({ length: 129 }, (_, i) => `Site_${i}`),
    },
  };
  for (const [label, payload] of Object.entries(hostile)) {
    const res = await client.call('lf_save_character', payload);
    check(`hostile payload rejected: ${label}`, res?.ok === false, JSON.stringify(res).slice(0, 120));
  }

  const after = await client.call('lf_load_character', { characterId: charId });
  const finalDoc = after?.character || {};
  check(
    'stored state unchanged after hostile attempts',
    finalDoc.seq === 3 && finalDoc.hasScanner === true && finalDoc.discoveries?.length === 3,
    `seq=${finalDoc.seq} hasScanner=${finalDoc.hasScanner} discoveries=${finalDoc.discoveries?.length}`,
  );

  client.close();
  return finish();
}

function finish() {
  const failed = results.filter(([, ok]) => !ok);
  console.log(`\nSUMMARY: ${results.length - failed.length} passed, ${failed.length} failed`);
  process.exit(failed.length === 0 ? 0 : 1);
}

main().catch((e) => {
  console.error('FATAL', e);
  process.exit(1);
});
