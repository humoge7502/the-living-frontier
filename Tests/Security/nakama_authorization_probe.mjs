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
//   6. account A saves a second character id that exists only on account A (setup for 7-10)
//   7. account B cannot list items from a character id that exists only on account A
//   8. account A can list its own item (Frontier Exchange lf_market_list)
//   9. account B cannot buy with account A's character as the buyer (character_not_found)
//  10. account B cannot cancel account A's listing (not_seller)
//  11. account A can cancel its own listing (refunded) - state left clean
//  12. account A creates a guild; account B cannot create/join with account A's character
//  13. account B joins A's guild as its own character; a member cannot kick the leader
//  14. account B leaves; leaving again is not_in_guild; A (last member) leaving disbands the guild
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
  let userId = null;
  try {
    userId = JSON.parse(Buffer.from(body.token.split('.')[1], 'base64url').toString()).uid;
  } catch {
    /* handled by callers that need it */
  }
  return { token: body.token, userId };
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

function doc(characterId, inventoryCount, credits = 0) {
  return {
    characterId,
    idempotencyKey: 'probe-' + hex(12),
    seq: 1,
    name: 'AuthProbe',
    level: 1,
    xp: 0,
    credits,
    hasScanner: false,
    position: { x: 1.0, y: 2.0, z: 96.0 },
    inventory: [{ id: 'FerriteShard', count: inventoryCount }],
  };
}

async function main() {
  // 1. no token -> 401
  const unauth = await fetch(`${BASE}/v2/account`);
  check('HTTP API rejects unauthenticated account request', unauth.status === 401, `status ${unauth.status}`);

  const worldAuth = await auth('world_main@livingfrontier.local', 'local-dev-password');
  const world = await RpcClient.connect(worldAuth.token);
  let worldHasWorldAccess = false;
  try {
    const before = await world.call('lf_load_world', {});
    worldHasWorldAccess = before?.ok === true;
    check('world account can read the world document', worldHasWorldAccess, `seq ${before?.seq}`);
    const seqBefore = before?.seq ?? 0;
    const structures = Array.isArray(before?.structures) ? before.structures : [];
    const settlements = Array.isArray(before?.settlements) ? before.settlements : [];

    // 2 + 3. a normal player must be refused both ways
    const authA = await auth(`authprobe-a-${hex(10)}@livingfrontier.local`, 'auth-probe-password');
    const authB = await auth(`authprobe-b-${hex(10)}@livingfrontier.local`, 'auth-probe-password');
    const playerA = await RpcClient.connect(authA.token);
    const playerB = await RpcClient.connect(authB.token);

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

    // 6-12. Frontier Exchange cross-account isolation (2026-12-30)
    // A character id is bound to its account: B cannot escrow from, spend or refund A's character.
    // A saves a character id that exists ONLY on account A (B never saved this id).
    const privateAChar = 'char_priv_' + hex(8);
    const savedPrivA = await playerA.call('lf_save_character', doc(privateAChar, 3));
    check('account A saves a second private character', savedPrivA?.ok === true, JSON.stringify(savedPrivA).slice(0, 120));

    const listingId = 'lst_authprobe_' + hex(8);
    const listWithForeignChar = await playerB.call('lf_market_list', {
      listingId, characterId: privateAChar, itemId: 'FerriteShard', count: 1, price: 5,
    });
    check('account B cannot list items from account A\'s character',
      listWithForeignChar?.ok === false && listWithForeignChar?.error === 'character_not_found',
      JSON.stringify(listWithForeignChar).slice(0, 140));

    const listOwn = await playerA.call('lf_market_list', {
      listingId, characterId: charId, itemId: 'FerriteShard', count: 1, price: 5,
    });
    check('account A lists one of its own FerriteShard', listOwn?.ok === true, JSON.stringify(listOwn).slice(0, 140));

    const buyWithForeignChar = await playerB.call('lf_market_buy', {
      listingId, sellerUserId: authA.userId, buyerCharacterId: privateAChar,
    });
    check('account B cannot buy with account A\'s character as the buyer',
      buyWithForeignChar?.ok === false && buyWithForeignChar?.error === 'character_not_found',
      JSON.stringify(buyWithForeignChar).slice(0, 140));

    const cancelAsOther = await playerB.call('lf_market_cancel', { listingId, sellerUserId: authA.userId });
    check('account B cannot cancel account A\'s listing',
      cancelAsOther?.ok === false && cancelAsOther?.error === 'not_seller',
      JSON.stringify(cancelAsOther).slice(0, 140));

    const cancelOwn = await playerA.call('lf_market_cancel', { listingId, sellerUserId: authA.userId });
    check('account A cancels its own listing (refunded, state left clean)',
      cancelOwn?.ok === true && cancelOwn?.status === 'cancelled' && cancelOwn?.refunded === 1,
      JSON.stringify(cancelOwn).slice(0, 140));

    // 13-20. Frontier Guilds cross-account isolation (2026-12-30)
    // A guild's membership checks are account-scoped: B cannot use A's character, and only the
    // guild leader may kick. The guild is disbanded at the end so no test state is left behind.
    const guildId = 'gld_authprobe_' + hex(8);
    const guildTag = ('AP' + hex(3).toUpperCase()).slice(0, 5);
    const guildCreate = await playerA.call('lf_guild_create', {
      guildId, name: 'Auth Probe Guild', tag: guildTag, characterId: charId,
    });
    check('account A creates a guild', guildCreate?.ok === true && guildCreate?.applied === true,
      JSON.stringify(guildCreate).slice(0, 140));

    const guildForeignChar = await playerB.call('lf_guild_create', {
      guildId: 'gld_authprobe_b_' + hex(6), name: 'Foreign Guild', tag: ('BQ' + hex(3).toUpperCase()).slice(0, 5),
      characterId: privateAChar,
    });
    check('account B cannot create a guild with account A\'s character',
      guildForeignChar?.ok === false && guildForeignChar?.error === 'character_not_found',
      JSON.stringify(guildForeignChar).slice(0, 140));

    const guildJoinForeign = await playerB.call('lf_guild_join', { guildId, characterId: privateAChar });
    check('account B cannot join with account A\'s character',
      guildJoinForeign?.ok === false && guildJoinForeign?.error === 'character_not_found',
      JSON.stringify(guildJoinForeign).slice(0, 140));

    const guildJoinOwn = await playerB.call('lf_guild_join', { guildId, characterId: charId });
    check('account B joins A\'s guild with its own character (2 members)',
      guildJoinOwn?.ok === true && guildJoinOwn?.memberCount === 2, JSON.stringify(guildJoinOwn).slice(0, 140));

    const guildKickAsMember = await playerB.call('lf_guild_kick', { guildId, targetUserId: authA.userId });
    check('a member cannot kick the guild leader',
      guildKickAsMember?.ok === false && guildKickAsMember?.error === 'not_leader',
      JSON.stringify(guildKickAsMember).slice(0, 140));

    const guildLeaveB = await playerB.call('lf_guild_leave', { guildId });
    check('account B leaves the guild', guildLeaveB?.ok === true && guildLeaveB?.left === true && guildLeaveB?.disbanded === false,
      JSON.stringify(guildLeaveB).slice(0, 140));

    const guildLeaveAgain = await playerB.call('lf_guild_leave', { guildId });
    check('account B cannot leave a guild it is no longer in',
      guildLeaveAgain?.ok === false && guildLeaveAgain?.error === 'not_in_guild',
      JSON.stringify(guildLeaveAgain).slice(0, 140));

    const guildLeaveA = await playerA.call('lf_guild_leave', { guildId });
    check('account A leaves last -> guild disbanded (state left clean)',
      guildLeaveA?.ok === true && guildLeaveA?.disbanded === true, JSON.stringify(guildLeaveA).slice(0, 140));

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
