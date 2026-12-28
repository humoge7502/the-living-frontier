// THE LIVING FRONTIER - backend authorization probe (who may call what).
//
// The smoke suites prove that legitimate calls work. This probe proves that illegitimate ones
// are refused:
//   1. the HTTP API rejects a request without a bearer token
//   2. a normal player account cannot read the shared world document (lf_load_world)
//   3. a normal player account cannot overwrite it (lf_save_world) - the attempted payload is the
//      CURRENT document at seq+1, so even an accidental success would not destroy data; the check
//      afterwards reads the world back as the world account and requires the seq to be unchanged
//   4. a character saved by account A is not readable through account B (lf_load_character)
//   5. account B writing the same characterId stores its own row and leaves A's document untouched
//
// Usage: node Tests/Security/nakama_authorization_probe.mjs [base_url] [server_key]
// Exit 0 only when every check passes.

const BASE = process.argv[2] || 'http://127.0.0.1:7350';
const HOST_KEY = process.argv[3] || process.env.NAKAMA_SERVER_KEY || 'defaultkey';
const WS_URL = BASE.replace(/^http/, 'ws') + '/ws';
const hex = (n = 10) => Array.from({ length: n }, () => '0123456789abcdef'[Math.floor(Math.random() * 16)]).join('');

const results = [];
function check(name, passed, detail = '') {
  results.push([name, passed]);
  console.log(`${passed ? 'PASS' : 'FAIL'}  ${name}${detail ? ' — ' + detail : ''}`);
}

async function auth(email, password) {
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: { Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'), 'Content-Type': 'application/json' },
    body: JSON.stringify({ email, password }),
  });
  const body = await res.json();
  if (!body.token) throw new Error(`auth failed for ${email}: ${JSON.stringify(body)}`);
  return body.token;
}

class RpcClient {
  constructor(ws) {
    this.ws = ws;
    this.pending = new Map();
    this.seq = 0;
  }
  static connect(token) {
    return new Promise((resolve, reject) => {
      const ws = new WebSocket(`${WS_URL}?token=${encodeURIComponent(token)}&format=json`);
      const c = new RpcClient(ws);
      ws.onmessage = (ev) => {
        let m;
        try { m = JSON.parse(ev.data); } catch { return; }
        if (m.cid && c.pending.has(m.cid)) {
          const r = c.pending.get(m.cid);
          c.pending.delete(m.cid);
          let payload = m.rpc?.payload ?? '{}';
          if (typeof payload === 'string') { try { payload = JSON.parse(payload); } catch { /* keep */ } }
          r(payload);
        }
      };
      ws.onerror = () => reject(new Error('websocket error'));
      ws.onopen = () => resolve(c);
      setTimeout(() => reject(new Error('websocket connect timeout')), 10000);
    });
  }
  call(id, payload) {
    const cid = `c${++this.seq}`;
    return new Promise((resolve) => {
      const t = setTimeout(() => { this.pending.delete(cid); resolve({ transportError: 'timeout' }); }, 12000);
      this.pending.set(cid, (v) => { clearTimeout(t); resolve(v); });
      this.ws.send(JSON.stringify({ cid, rpc: { id, payload: JSON.stringify(payload) } }));
    });
  }
  close() { try { this.ws.close(); } catch { /* */ } }
}

function doc(characterId, inventoryCount) {
  return {
    characterId,
    idempotencyKey: 'probe-' + hex(12),
    seq: 1,
    name: 'AuthProbe',
    level: 1,
    xp: 0,
    hasScanner: false,
    position: { x: 1.0, y: 2.0, z: 96.0 },
    inventory: [{ id: 'FerriteShard', count: inventoryCount }],
  };
}

async function main() {
  // 1. no token -> 401
  const unauth = await fetch(`${BASE}/v2/account`);
  check('HTTP API rejects unauthenticated account request', unauth.status === 401, `status ${unauth.status}`);

  const worldToken = await auth('world_main@livingfrontier.local', 'local-dev-password');
  const world = await RpcClient.connect(worldToken);
  let worldHasWorldAccess = false;
  try {
    const before = await world.call('lf_load_world', {});
    worldHasWorldAccess = before?.ok === true;
    check('world account can read the world document', worldHasWorldAccess, `seq ${before?.seq}`);
    const seqBefore = before?.seq ?? 0;
    const structures = Array.isArray(before?.structures) ? before.structures : [];
    const settlements = Array.isArray(before?.settlements) ? before.settlements : [];

    // 2 + 3. a normal player must be refused both ways
    const playerA = await RpcClient.connect(await auth(`authprobe-a-${hex(10)}@livingfrontier.local`, 'auth-probe-password'));
    const playerB = await RpcClient.connect(await auth(`authprobe-b-${hex(10)}@livingfrontier.local`, 'auth-probe-password'));

    const readWorld = await playerA.call('lf_load_world', {});
    check('normal player is refused lf_load_world', readWorld?.ok === false && readWorld?.error === 'forbidden', JSON.stringify(readWorld).slice(0, 120));

    const saveWorld = await playerA.call('lf_save_world', {
      idempotencyKey: 'probe-' + hex(12), seq: seqBefore + 1, structures, settlements,
    });
    check('normal player is refused lf_save_world', saveWorld?.ok === false && saveWorld?.error === 'forbidden', JSON.stringify(saveWorld).slice(0, 120));

    const after = await world.call('lf_load_world', {});
    check('world document unchanged after the refused write attempt', (after?.seq ?? -1) === seqBefore, `seq ${seqBefore} -> ${after?.seq}`);

    // 4 + 5. character documents are per-account
    const charId = 'char_authprobe_' + hex(8);
    const savedA = await playerA.call('lf_save_character', doc(charId, 7));
    check('account A saves its character', savedA?.ok === true, JSON.stringify(savedA).slice(0, 120));

    const foreignLoad = await playerB.call('lf_load_character', { characterId: charId });
    const foreignDoc = foreignLoad?.character || {};
    const foreignFound = foreignLoad?.found === true && Array.isArray(foreignDoc.inventory) && foreignDoc.inventory.length > 0;
    check('account B cannot read account A\'s character through lf_load_character', !foreignFound, JSON.stringify(foreignLoad).slice(0, 160));

    const savedB = await playerB.call('lf_save_character', doc(charId, 99));
    const mineAgain = await playerA.call('lf_load_character', { characterId: charId });
    // lf_load_character returns { ok, found, character: <stored document> }.
    const aDocument = mineAgain?.character || {};
    const aInventory = Array.isArray(aDocument.inventory) ? aDocument.inventory : [];
    const aCount = aInventory.find((s) => s.id === 'FerriteShard')?.count;
    check('account B writing the same characterId does not touch A\'s document', savedB?.ok === true && aCount === 7, `A inventory count now ${aCount}`);

    playerA.close();
    playerB.close();
  } finally {
    world.close();
  }

  const failed = results.filter(([, ok]) => !ok).length;
  console.log(`\nSUMMARY: ${results.length - failed} passed, ${failed} failed`);
  process.exit(failed === 0 ? 0 : 1);
}

main().catch((e) => {
  console.error('FATAL', e);
  process.exit(1);
});
