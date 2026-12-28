// THE LIVING FRONTIER - mission completion persistence/validation test.
//
// The mission chain itself is decided by the authoritative game server (ULFMissionComponent).
// The backend only stores the list of completed mission ids ("missions") in the character
// document, with the same shape/cardinality guards as the discovery journal. This suite verifies
// the wire contract over the realtime WebSocket the game client uses.
//
// Usage: node Tests/Integration/nakama_missions_smoke.mjs [base_url] [server_key]
// Exit 0 = all checks passed.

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
    body: JSON.stringify({ email: `missions-${hex(12)}@livingfrontier.local`, password: 'missions-smoke-password' }),
  });
  const body = await res.json();
  if (!body.token) throw new Error(`authentication failed: ${JSON.stringify(body)}`);
  return body.token;
}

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

async function main() {
  let client;
  try {
    client = await RpcClient.connect(await authenticate());
    check('authenticate', true);
  } catch (e) {
    check('authenticate', false, e.message);
    return finish();
  }

  const characterId = 'char_' + hex(10);
  const doc = {
    characterId,
    idempotencyKey: 'key-' + hex(12),
    seq: 1,
    name: 'Wayfinder',
    level: 2,
    xp: 125,
    credits: 65,
    hasScanner: true,
    position: { x: 0, y: 0, z: 250 },
    inventory: [{ id: 'FerriteShard', count: 2 }],
    discoveries: ['Site_Spawn'],
    missions: ['mission_first_light', 'mission_foothold'],
  };

  const saved = await client.call('lf_save_character', doc);
  check('a character with completed missions saves', saved?.ok === true && saved?.applied === true, JSON.stringify(saved));

  const loaded = await client.call('lf_load_character', { characterId });
  check(
    'completed missions round-trip exactly (order and ids)',
    Array.isArray(loaded?.character?.missions) &&
      loaded.character.missions.length === 2 &&
      loaded.character.missions[0] === 'mission_first_light' &&
      loaded.character.missions[1] === 'mission_foothold',
    JSON.stringify(loaded?.character?.missions),
  );

  // Legacy document: a save without a missions field is still accepted and normalises to [].
  const legacy = { ...doc, idempotencyKey: 'key-' + hex(12), seq: 2, missions: undefined };
  delete legacy.missions;
  const legacySave = await client.call('lf_save_character', legacy);
  const legacyLoad = await client.call('lf_load_character', { characterId });
  check(
    'a save without missions is accepted and stores an empty list',
    legacySave?.ok === true && Array.isArray(legacyLoad?.character?.missions) && legacyLoad.character.missions.length === 0,
    JSON.stringify(legacySave),
  );

  // Put the two missions back for the hostile checks.
  const restored = { ...doc, idempotencyKey: 'key-' + hex(12), seq: 3 };
  const restoredSave = await client.call('lf_save_character', restored);
  check('missions can be saved again after the legacy save', restoredSave?.ok === true && restoredSave?.seq === 3, JSON.stringify(restoredSave));

  const dup = await client.call('lf_save_character', {
    ...restored, idempotencyKey: 'key-' + hex(12), seq: 4,
    missions: ['mission_first_light', 'mission_first_light'],
  });
  check('duplicate mission ids are rejected', dup?.ok === false && dup?.error === 'duplicate_mission_id', JSON.stringify(dup));

  const badId = await client.call('lf_save_character', {
    ...restored, idempotencyKey: 'key-' + hex(12), seq: 4,
    missions: ['mission bad/id'],
  });
  check('an unsafe mission id is rejected', badId?.ok === false && badId?.error === 'invalid_mission_id', JSON.stringify(badId));

  const notArray = await client.call('lf_save_character', {
    ...restored, idempotencyKey: 'key-' + hex(12), seq: 4,
    missions: 'mission_first_light',
  });
  check('a non-array missions value is rejected', notArray?.ok === false && notArray?.error === 'invalid_missions', JSON.stringify(notArray));

  const tooMany = await client.call('lf_save_character', {
    ...restored, idempotencyKey: 'key-' + hex(12), seq: 4,
    missions: Array.from({ length: 65 }, (_, i) => 'mission_' + i),
  });
  check('more than 64 missions is rejected', tooMany?.ok === false && tooMany?.error === 'missions_too_large', JSON.stringify(tooMany));

  const stillThere = await client.call('lf_load_character', { characterId });
  check(
    'the stored character is unchanged after the rejected saves',
    stillThere?.character?.seq === 3 &&
      Array.isArray(stillThere?.character?.missions) &&
      stillThere.character.missions.length === 2,
    JSON.stringify({ seq: stillThere?.character?.seq, missions: stillThere?.character?.missions }),
  );

  const unauth = await fetch(`${BASE}/v2/rpc/lf_save_character`, { method: 'POST', body: '{}' });
  check('the save RPC still requires authentication (HTTP 401)', unauth.status === 401, `status ${unauth.status}`);

  client.close();
  finish();
}

main().catch((e) => {
  check('unexpected exception', false, e?.stack || String(e));
  finish();
});
