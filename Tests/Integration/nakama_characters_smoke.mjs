// THE LIVING FRONTIER - character creation and selection-list integration test.
//
// Drives the new lf_list_characters / lf_create_character RPCs over the realtime WebSocket
// against the live dev stack, then verifies that the created documents are ordinary character
// saves (loadable, savable, sequence-guarded).
//
// Verifies:
//   1. a fresh account has no characters
//   2. creating a character returns a server-generated safe id and a starter document
//   3. a second character gets a distinct id
//   4. the selection list returns summaries for the caller only
//   5. duplicate names are refused (case-insensitive)
//   6. empty, too long and control-character names are refused
//   7. the per-account cap (8) is enforced
//   8. another account's list is empty and it cannot load the first account's character
//   9. two accounts may use the same display name
//  10. a created character accepts normal saves and its summary updates
//  11. a stale save is refused and the stored document is unchanged
//  12. the RPC is not reachable without authentication (HTTP 401)
//
// Usage: node Tests/Integration/nakama_characters_smoke.mjs [base_url] [server_key]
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

async function authenticate(prefix) {
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: {
      Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'),
      'Content-Type': 'application/json',
    },
    body: JSON.stringify({ email: `${prefix}-${hex(12)}@livingfrontier.local`, password: 'characters-smoke-password' }),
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

function finish() {
  const failed = results.filter(([, ok]) => !ok).length;
  console.log(`\nSUMMARY: ${results.length - failed} passed, ${failed} failed`);
  process.exit(failed ? 1 : 0);
}

async function main() {
  let tokenA;
  let tokenB;
  try {
    tokenA = await authenticate('chars-a');
    check('account A authenticates', true);
    tokenB = await authenticate('chars-b');
    check('account B authenticates', true);
  } catch (e) {
    check('authenticate', false, e.message);
    return finish();
  }

  const a = await RpcClient.connect(tokenA);
  const b = await RpcClient.connect(tokenB);

  // 1. Fresh account.
  const empty = await a.call('lf_list_characters', {});
  check(
    'a fresh account has no characters',
    empty?.ok === true && Array.isArray(empty.characters) && empty.characters.length === 0,
    JSON.stringify(empty),
  );

  // 2. Create the first character.
  const first = await a.call('lf_create_character', { name: 'Warden' });
  const firstDoc = first?.character || {};
  check(
    'creating a character returns a server-generated safe id and starter document',
    first?.ok === true &&
      typeof firstDoc.characterId === 'string' &&
      /^char_[0-9a-f]{12}$/.test(firstDoc.characterId) &&
      firstDoc.name === 'Warden' &&
      firstDoc.level === 1 &&
      firstDoc.xp === 0 &&
      firstDoc.credits === 0 &&
      firstDoc.hasScanner === false &&
      firstDoc.seq === 1 &&
      Array.isArray(firstDoc.inventory) &&
      firstDoc.inventory.length === 0 &&
      Array.isArray(firstDoc.discoveries) &&
      firstDoc.discoveries.length === 0 &&
      firstDoc.position?.z === 250,
    JSON.stringify(firstDoc),
  );
  const firstId = firstDoc.characterId;

  // 3. Second character.
  const second = await a.call('lf_create_character', { name: 'Scout' });
  const secondDoc = second?.character || {};
  check(
    'a second character gets a distinct id',
    second?.ok === true && /^char_[0-9a-f]{12}$/.test(secondDoc.characterId || '') && secondDoc.characterId !== firstId,
    JSON.stringify(second),
  );

  // 4. The list returns summaries, not full save documents.
  const listed = await a.call('lf_list_characters', {});
  const listA = Array.isArray(listed?.characters) ? listed.characters : [];
  check(
    'the selection list returns both characters as summaries',
    listed?.ok === true &&
      listA.length === 2 &&
      listA.every((c) => /^char_[0-9a-f]{12}$/.test(c.characterId) && typeof c.name === 'string' && typeof c.level === 'number') &&
      listA.map((c) => c.name).sort().join(',') === 'Scout,Warden',
    JSON.stringify(listA),
  );
  check(
    'summaries do not leak inventory or position',
    listA.every((c) => c.inventory === undefined && c.position === undefined),
    JSON.stringify(listA[0] || {}),
  );

  // 5. Duplicate names (case-insensitive).
  const dup = await a.call('lf_create_character', { name: 'warden' });
  check('duplicate names are refused case-insensitively', dup?.ok === false && dup?.error === 'name_taken', JSON.stringify(dup));

  // 6. Invalid names.
  const blank = await a.call('lf_create_character', { name: '   ' });
  const long = await a.call('lf_create_character', { name: 'x'.repeat(33) });
  const control = await a.call('lf_create_character', { name: 'Bad\u0001Name' });
  check(
    'empty, too long and control-character names are refused',
    blank?.error === 'invalid_name' && long?.error === 'invalid_name' && control?.error === 'invalid_name',
    `${JSON.stringify(blank)} ${JSON.stringify(long)} ${JSON.stringify(control)}`,
  );
  const notObject = await a.call('lf_create_character', 'not-an-object');
  check('a non-object create payload is refused', notObject?.ok === false && notObject?.error === 'invalid_payload', JSON.stringify(notObject));

  // 7. Cap of 8.
  const fillNames = ['Builder', 'Surveyor', 'Pathfinder', 'Courier', 'Archivist', 'Botanist'];
  let filled = 0;
  for (const name of fillNames) {
    const r = await a.call('lf_create_character', { name });
    if (r?.ok === true) filled++;
  }
  check('six more characters can be created up to the cap', filled === 6, `created ${filled}/6`);
  const ninth = await a.call('lf_create_character', { name: 'Ninth' });
  check('a ninth character is refused with too_many_characters', ninth?.ok === false && ninth?.error === 'too_many_characters', JSON.stringify(ninth));
  const full = await a.call('lf_list_characters', {});
  check('the capped account lists exactly 8 characters', full?.characters?.length === 8, `count ${full?.characters?.length}`);

  // 8. Cross-account isolation.
  const listB = await b.call('lf_list_characters', {});
  check('account B sees its own empty list', listB?.ok === true && Array.isArray(listB.characters) && listB.characters.length === 0, JSON.stringify(listB));
  const foreignLoad = await b.call('lf_load_character', { characterId: firstId });
  check("account B cannot load account A's character", foreignLoad?.ok === true && foreignLoad?.found === false, JSON.stringify(foreignLoad));

  // 9. Same display name on another account is fine.
  const bCreate = await b.call('lf_create_character', { name: 'Warden' });
  check('another account may use the same display name', bCreate?.ok === true && /^char_[0-9a-f]{12}$/.test(bCreate?.character?.characterId || ''), JSON.stringify(bCreate));

  // 10. Created characters are ordinary save documents.
  const loaded = await a.call('lf_load_character', { characterId: firstId });
  check('a created character can be loaded', loaded?.ok === true && loaded?.found === true && loaded?.character?.name === 'Warden', JSON.stringify(loaded).slice(0, 160));

  const progressed = {
    ...(loaded.character || {}),
    idempotencyKey: 'key-' + hex(12),
    seq: 2,
    level: 2,
    xp: 150,
    credits: 25,
    inventory: [{ id: 'FerriteShard', count: 4 }],
  };
  delete progressed.updatedAt;
  const saved = await a.call('lf_save_character', progressed);
  check('a created character accepts a normal save', saved?.ok === true && saved?.applied === true && saved?.seq === 2, JSON.stringify(saved));
  const afterSave = await a.call('lf_list_characters', {});
  const ward = (afterSave?.characters || []).find((c) => c.characterId === firstId);
  check('the selection summary reflects the saved progress', ward?.level === 2 && ward?.xp === 150 && ward?.seq === 2, JSON.stringify(ward));

  // 11. Stale writes still refused.
  const stale = await a.call('lf_save_character', {
    ...progressed,
    idempotencyKey: 'key-' + hex(12),
    seq: 1,
    level: 1,
    inventory: [{ id: 'FerriteShard', count: 99 }],
  });
  check('a stale save against a created character is refused', stale?.ok === false && stale?.error === 'stale_sequence', JSON.stringify(stale));
  const unchanged = await a.call('lf_load_character', { characterId: firstId });
  check(
    'the stored document is unchanged after the refused stale save',
    unchanged?.character?.seq === 2 && unchanged?.character?.level === 2 && unchanged?.character?.inventory?.[0]?.count === 4,
    JSON.stringify(unchanged?.character || {}).slice(0, 160),
  );

  // 12. Unauthenticated HTTP RPC is rejected.
  const unauth = await fetch(`${BASE}/v2/rpc/lf_list_characters`, { method: 'POST', body: '{}' });
  check('the RPC is refused without authentication (HTTP 401)', unauth.status === 401, `status ${unauth.status}`);

  a.close();
  b.close();
  finish();
}

main().catch((e) => {
  check('unexpected exception', false, e?.stack || String(e));
  finish();
});
