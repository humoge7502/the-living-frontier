// THE LIVING FRONTIER - Frontier Guilds (backend) smoke test.
//
// Exercises the persisted guild RPCs over the realtime socket with throwaway accounts:
// founder (Aria), bob (Bram), carol (Cora), dave (Dax) and 15 filler accounts for the member cap.
//
//   1. create a guild (idempotent guildId replay; another account cannot reuse the id)
//   2. validation: tag format, name length/control-character normalisation, character ownership
//   3. tag uniqueness across guilds
//   4. info / list / my views
//   5. join (cap 16), re-join is a duplicate no-op, one guild per account, unknown guild/character
//   6. kick: leader only, not self, not a non-member; kicked member's pointer is cleared
//   7. leave: non-member refused; leader leaving auto-promotes the next member
//   8. the last member leaving disbands the guild (record removed, tag reusable)
//   9. guild_full at 16 members
//  10. guild mutation RPCs share the economy rate limit: first 120 calls per account are
//      processed, calls 121-125 get rate_limited, another account is unaffected, reads stay free
//
// Usage: node Tests/Integration/nakama_guild_smoke.mjs [base_url] [server_key]
// Exit 0 = all checks passed. Cleans up every guild it creates (all disbanded at the end).

const BASE = process.argv[2] || 'http://127.0.0.1:7350';
const HOST_KEY = process.argv[3] || process.env.NAKAMA_SERVER_KEY || 'defaultkey';
const WS_URL = BASE.replace(/^http/, 'ws') + '/ws';

const results = [];
function check(name, passed, detail = '') {
  results.push([name, passed]);
  console.log(`${passed ? 'PASS' : 'FAIL'}  ${name}${detail ? ' — ' + detail : ''}`);
}

const hex = (n = 10) => Array.from({ length: n }, () => '0123456789abcdef'[Math.floor(Math.random() * 16)]).join('');

async function authenticate(email) {
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: {
      Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'),
      'Content-Type': 'application/json',
    },
    body: JSON.stringify({ email, password: 'guild-smoke-password' }),
  });
  const body = await res.json();
  if (!body.token) throw new Error(`authentication failed: ${JSON.stringify(body)}`);
  let userId = null;
  try {
    userId = JSON.parse(Buffer.from(body.token.split('.')[1], 'base64url').toString()).uid;
  } catch {
    /* handled below */
  }
  if (!userId) throw new Error('could not read uid from the session token');
  return { token: body.token, userId };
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
      ws.onmessage = (ev) => {
        let msg;
        try {
          msg = JSON.parse(ev.data);
        } catch {
          return;
        }
        const entry = msg.cid && client.pending.get(msg.cid);
        if (!entry) return;
        clearTimeout(entry.timer);
        client.pending.delete(msg.cid);
        if (msg.error) {
          entry.resolve({ transportError: msg.error });
          return;
        }
        let payload = msg.rpc?.payload ?? '{}';
        if (typeof payload === 'string') {
          try {
            payload = JSON.parse(payload);
          } catch {
            /* keep as string */
          }
        }
        entry.resolve(payload);
      };
      ws.onerror = () => reject(new Error('websocket error'));
      ws.onopen = () => resolve(client);
      setTimeout(() => reject(new Error('websocket connect timeout')), 10000);
    });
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

function doc(characterId, name) {
  return {
    characterId,
    idempotencyKey: 'key-' + hex(12),
    seq: 1,
    name,
    level: 1,
    xp: 0,
    credits: 0,
    hasScanner: false,
    position: { x: 0, y: 0, z: 100 },
    inventory: [{ id: 'FerriteShard', count: 1 }],
  };
}

async function main() {
  const runId = hex(8);
  const tagBase = runId.slice(0, 2).toUpperCase();
  let founder;
  let bob;
  let carol;
  let dave;
  try {
    founder = await authenticate(`guild-alice-${runId}@livingfrontier.local`);
    bob = await authenticate(`guild-bob-${runId}@livingfrontier.local`);
    carol = await authenticate(`guild-carol-${runId}@livingfrontier.local`);
    dave = await authenticate(`guild-dave-${runId}@livingfrontier.local`);
    check('four accounts authenticate', true);
  } catch (e) {
    check('four accounts authenticate', false, e.message);
    return finish();
  }

  const ac = await RpcClient.connect(founder.token);
  const bc = await RpcClient.connect(bob.token);
  const cc = await RpcClient.connect(carol.token);
  const dc = await RpcClient.connect(dave.token);

  const aId = 'char_ga_' + runId;
  const bId = 'char_gb_' + runId;
  const cId = 'char_gc_' + runId;
  const dId = 'char_gd_' + runId;
  check('four characters save', (await ac.call('lf_save_character', doc(aId, 'Aria')))?.ok === true
    && (await bc.call('lf_save_character', doc(bId, 'Bram')))?.ok === true
    && (await cc.call('lf_save_character', doc(cId, 'Cora')))?.ok === true
    && (await dc.call('lf_save_character', doc(dId, 'Dax')))?.ok === true);

  const g1 = 'gld_' + runId + '_1';
  const g2 = 'gld_' + runId + '_2';
  const starTag = (tagBase + 'S').slice(0, 4);

  // --- 1. create ----------------------------------------------------------------------------
  const created = await ac.call('lf_guild_create', { guildId: g1, name: 'Starfall Cooperative', tag: starTag.toLowerCase(), characterId: aId });
  check('guild create applies (lowercase tag normalised)',
    created?.ok === true && created?.applied === true && created?.tag === starTag && created?.memberCount === 1,
    JSON.stringify(created));
  const replay = await ac.call('lf_guild_create', { guildId: g1, name: 'Starfall Cooperative', tag: starTag, characterId: aId });
  check('replayed guildId is a duplicate no-op', replay?.ok === true && replay?.duplicate === true, JSON.stringify(replay));
  const otherSameId = await bc.call('lf_guild_create', { guildId: g1, name: 'Hijack', tag: 'HIJK', characterId: bId });
  check('another account cannot reuse an existing guildId',
    otherSameId?.ok === false && otherSameId?.error === 'guild_exists', JSON.stringify(otherSameId));
  const secondOwn = await ac.call('lf_guild_create', { guildId: g2, name: 'Second Guild', tag: 'SECD', characterId: aId });
  check('one guild per account on create',
    secondOwn?.ok === false && secondOwn?.error === 'already_in_guild', JSON.stringify(secondOwn));

  // --- 2. validation -------------------------------------------------------------------------
  const badTagLong = await dc.call('lf_guild_create', { guildId: 'gld_' + hex(8), name: 'X', tag: 'TOOLONG', characterId: dId });
  check('6-char tag refused', badTagLong?.ok === false && badTagLong?.error === 'invalid_tag', JSON.stringify(badTagLong));
  const badTagShort = await dc.call('lf_guild_create', { guildId: 'gld_' + hex(8), name: 'X', tag: 'A', characterId: dId });
  check('1-char tag refused', badTagShort?.ok === false && badTagShort?.error === 'invalid_tag', JSON.stringify(badTagShort));
  const badTagSym = await dc.call('lf_guild_create', { guildId: 'gld_' + hex(8), name: 'X', tag: 'A-B', characterId: dId });
  check('symbol tag refused', badTagSym?.ok === false && badTagSym?.error === 'invalid_tag', JSON.stringify(badTagSym));
  const emptyName = await dc.call('lf_guild_create', { guildId: 'gld_' + hex(8), name: '   ', tag: 'WXYZ', characterId: dId });
  check('blank name refused', emptyName?.ok === false && emptyName?.error === 'invalid_name', JSON.stringify(emptyName));
  const longName = await dc.call('lf_guild_create', { guildId: 'gld_' + hex(8), name: 'N'.repeat(33), tag: 'WXYZ', characterId: dId });
  check('33-char name refused', longName?.ok === false && longName?.error === 'invalid_name', JSON.stringify(longName));
  const badId = await dc.call('lf_guild_create', { guildId: 'bad id!', name: 'X', tag: 'WXYZ', characterId: dId });
  check('unsafe guildId refused', badId?.ok === false && badId?.error === 'invalid_guild_id', JSON.stringify(badId));
  const unknownChar = await dc.call('lf_guild_create', { guildId: 'gld_' + hex(8), name: 'X', tag: 'WXYZ', characterId: 'char_missing_' + runId });
  check('unknown character refused on create',
    unknownChar?.ok === false && unknownChar?.error === 'character_not_found', JSON.stringify(unknownChar));

  // --- 3. tag uniqueness + name normalisation ------------------------------------------------
  const tagTaken = await dc.call('lf_guild_create', { guildId: 'gld_' + hex(8), name: 'Copycats', tag: starTag, characterId: dId });
  check('duplicate tag refused', tagTaken?.ok === false && tagTaken?.error === 'tag_taken', JSON.stringify(tagTaken));
  const gNight = 'gld_' + runId + '_night';
  const nightTag = (tagBase + 'N').slice(0, 4);
  const nightCreate = await bc.call('lf_guild_create', { guildId: gNight, name: '  Night\tWatch\n', tag: nightTag, characterId: bId });
  check('guild name control characters normalised', nightCreate?.ok === true && nightCreate?.name === 'Night Watch',
    JSON.stringify(nightCreate));

  // --- 4. info / list / my -------------------------------------------------------------------
  const info1 = await cc.call('lf_guild_info', { guildId: g1 });
  check('guild info returns the sheet',
    info1?.ok === true && info1?.found === true && info1?.guild?.name === 'Starfall Cooperative' &&
    info1?.guild?.tag === starTag && info1?.guild?.memberCount === 1 &&
    info1?.guild?.leaderName === 'Aria' && info1?.guild?.members?.[0]?.role === 'leader',
    JSON.stringify(info1).slice(0, 220));
  check('guild info members carry the account userId (the kick target)',
    info1?.guild?.members?.[0]?.userId === founder.userId, JSON.stringify(info1?.guild?.members));
  const infoMissing = await cc.call('lf_guild_info', { guildId: 'gld_missing_' + runId });
  check('unknown guild info is found:false', infoMissing?.ok === true && infoMissing?.found === false, JSON.stringify(infoMissing));
  const list1 = await dc.call('lf_guild_list', {});
  const listedG1 = (list1?.guilds ?? []).find((g) => g.guildId === g1);
  const listedNight = (list1?.guilds ?? []).find((g) => g.guildId === gNight);
  check('guild list shows both guilds with counts',
    list1?.ok === true && listedG1?.memberCount === 1 && listedG1?.tag === starTag && !!listedNight,
    JSON.stringify({ total: list1?.total, count: list1?.count }));
  const myA = await ac.call('lf_guild_my', {});
  const myD = await dc.call('lf_guild_my', {});
  check('my guild: founder inside, dave outside',
    myA?.ok === true && myA?.inGuild === true && myA?.guild?.guildId === g1 &&
    myD?.ok === true && myD?.inGuild === false,
    JSON.stringify({ myA: myA?.guild?.guildId, myD: myD?.inGuild }));

  // --- 5. join -------------------------------------------------------------------------------
  const bobJoin = await bc.call('lf_guild_join', { guildId: g1, characterId: bId });
  check('bob cannot join g1 while in his own guild',
    bobJoin?.ok === false && bobJoin?.error === 'already_in_guild', JSON.stringify(bobJoin));
  const bobLeaveNight = await bc.call('lf_guild_leave', { guildId: gNight });
  check('bob leaves his guild (disbands it)', bobLeaveNight?.ok === true && bobLeaveNight?.disbanded === true,
    JSON.stringify(bobLeaveNight));
  const bobJoin2 = await bc.call('lf_guild_join', { guildId: g1, characterId: bId });
  check('bob joins g1 after leaving', bobJoin2?.ok === true && bobJoin2?.memberCount === 2, JSON.stringify(bobJoin2));
  const bobJoinAgain = await bc.call('lf_guild_join', { guildId: g1, characterId: bId });
  check('re-join is a duplicate no-op', bobJoinAgain?.ok === true && bobJoinAgain?.duplicate === true,
    JSON.stringify(bobJoinAgain));
  const bobMy = await bc.call('lf_guild_my', {});
  check('bob my-guild is g1', bobMy?.ok === true && bobMy?.inGuild === true && bobMy?.guild?.guildId === g1);
  const joinMissing = await cc.call('lf_guild_join', { guildId: 'gld_missing_' + runId, characterId: cId });
  check('join unknown guild refused', joinMissing?.ok === false && joinMissing?.error === 'guild_not_found', JSON.stringify(joinMissing));
  const joinUnknownChar = await cc.call('lf_guild_join', { guildId: g1, characterId: 'char_missing_' + runId });
  check('join with unknown character refused',
    joinUnknownChar?.ok === false && joinUnknownChar?.error === 'character_not_found', JSON.stringify(joinUnknownChar));
  const joinBadPayload = await cc.call('lf_guild_join', { guildId: 'bad id!', characterId: cId });
  check('join unsafe payload refused', joinBadPayload?.ok === false && joinBadPayload?.error === 'invalid_payload', JSON.stringify(joinBadPayload));
  const carolJoin = await cc.call('lf_guild_join', { guildId: g1, characterId: cId });
  check('carol joins g1 (3 members)', carolJoin?.ok === true && carolJoin?.memberCount === 3, JSON.stringify(carolJoin));
  const info3 = await ac.call('lf_guild_info', { guildId: g1 });
  check('info shows three members with roles',
    info3?.guild?.memberCount === 3 &&
    info3?.guild?.members?.filter((m) => m.role === 'member').length === 2 &&
    info3?.guild?.members?.some((m) => m.name === 'Cora'), JSON.stringify(info3?.guild?.members));

  // --- 6. kick -------------------------------------------------------------------------------
  const bobKick = await bc.call('lf_guild_kick', { guildId: g1, targetUserId: carol.userId });
  check('non-leader cannot kick', bobKick?.ok === false && bobKick?.error === 'not_leader', JSON.stringify(bobKick));
  const kickSelf = await ac.call('lf_guild_kick', { guildId: g1, targetUserId: founder.userId });
  check('leader cannot kick self', kickSelf?.ok === false && kickSelf?.error === 'cannot_kick_self', JSON.stringify(kickSelf));
  const kickOutsider = await ac.call('lf_guild_kick', { guildId: g1, targetUserId: dave.userId });
  check('kicking a non-member refused', kickOutsider?.ok === false && kickOutsider?.error === 'member_not_found', JSON.stringify(kickOutsider));
  const kickCarol = await ac.call('lf_guild_kick', { guildId: g1, targetUserId: carol.userId });
  check('leader kicks carol (2 members left)', kickCarol?.ok === true && kickCarol?.kicked === true && kickCarol?.memberCount === 2,
    JSON.stringify(kickCarol));
  const carolMy = await cc.call('lf_guild_my', {});
  check('kicked member pointer cleared', carolMy?.ok === true && carolMy?.inGuild === false, JSON.stringify(carolMy));
  const infoAfterKick = await ac.call('lf_guild_info', { guildId: g1 });
  check('kicked member gone from the sheet',
    infoAfterKick?.guild?.memberCount === 2 && !infoAfterKick?.guild?.members?.some((m) => m.name === 'Cora'));

  // --- 7. leave + leader promotion -----------------------------------------------------------
  const daveLeave = await dc.call('lf_guild_leave', { guildId: g1 });
  check('non-member leave refused', daveLeave?.ok === false && daveLeave?.error === 'not_in_guild', JSON.stringify(daveLeave));
  const bobLeave = await bc.call('lf_guild_leave', { guildId: g1 });
  check('bob leaves (one member left)', bobLeave?.ok === true && bobLeave?.left === true && bobLeave?.disbanded === false && bobLeave?.memberCount === 1,
    JSON.stringify(bobLeave));
  const carolJoin2 = await cc.call('lf_guild_join', { guildId: g1, characterId: cId });
  check('carol rejoins g1 (2 members)', carolJoin2?.ok === true && carolJoin2?.memberCount === 2, JSON.stringify(carolJoin2));
  const aliceLeave = await ac.call('lf_guild_leave', { guildId: g1 });
  check('leader leaving auto-promotes the next member',
    aliceLeave?.ok === true && aliceLeave?.left === true && aliceLeave?.disbanded === false &&
    aliceLeave?.memberCount === 1 && aliceLeave?.newLeaderName === 'Cora', JSON.stringify(aliceLeave));
  const infoPromoted = await ac.call('lf_guild_info', { guildId: g1 });
  check('promoted member is now leader',
    infoPromoted?.guild?.leaderName === 'Cora' && infoPromoted?.guild?.members?.[0]?.role === 'leader' &&
    infoPromoted?.guild?.members?.[0]?.name === 'Cora', JSON.stringify(infoPromoted?.guild));

  // --- 8. last member disbands ---------------------------------------------------------------
  const carolLeave = await cc.call('lf_guild_leave', { guildId: g1 });
  check('last member leaving disbands the guild', carolLeave?.ok === true && carolLeave?.disbanded === true, JSON.stringify(carolLeave));
  const infoGone = await ac.call('lf_guild_info', { guildId: g1 });
  check('disbanded guild info is found:false', infoGone?.ok === true && infoGone?.found === false, JSON.stringify(infoGone));
  const list2 = await dc.call('lf_guild_list', {});
  check('disbanded guild leaves the list', !(list2?.guilds ?? []).some((g) => g.guildId === g1));
  const aliceMy = await ac.call('lf_guild_my', {});
  check('founder my-guild clear after disband', aliceMy?.ok === true && aliceMy?.inGuild === false, JSON.stringify(aliceMy));
  const g3 = 'gld_' + runId + '_3';
  const recreated = await ac.call('lf_guild_create', { guildId: g3, name: 'Starfall Reborn', tag: starTag, characterId: aId });
  check('disbanded tag is reusable', recreated?.ok === true && recreated?.applied === true, JSON.stringify(recreated));
  check('cleanup: reborn guild disbanded', (await ac.call('lf_guild_leave', { guildId: g3 }))?.disbanded === true);

  // --- 9. 16-member cap (guild_full) ----------------------------------------------------------
  const gFull = 'gld_' + runId + '_full';
  const fullTag = (tagBase + 'F').slice(0, 4);
  const fullCreate = await ac.call('lf_guild_create', { guildId: gFull, name: 'Full House', tag: fullTag, characterId: aId });
  check('full-guild container created', fullCreate?.ok === true && fullCreate?.memberCount === 1, JSON.stringify(fullCreate));
  const fillerClients = [];
  let filled = 1;
  let fillFailed = null;
  for (let i = 0; i < 15; i++) {
    const acc = await authenticate(`guild-fill-${runId}-${i}@livingfrontier.local`);
    const cl = await RpcClient.connect(acc.token);
    fillerClients.push(cl);
    const cid = `char_gf_${runId}_${i}`;
    const s = await cl.call('lf_save_character', doc(cid, 'Filler' + i));
    const j = await cl.call('lf_guild_join', { guildId: gFull, characterId: cid });
    if (s?.ok === true && j?.ok === true && j?.memberCount === filled + 1) {
      filled = j.memberCount;
    } else {
      fillFailed = { i, s, j };
      break;
    }
  }
  check('fifteen fillers join to reach 16 members', filled === 16 && fillFailed === null, JSON.stringify(fillFailed).slice(0, 200));
  const seventeenth = await bc.call('lf_guild_join', { guildId: gFull, characterId: bId });
  check('17th member refused with guild_full',
    seventeenth?.ok === false && seventeenth?.error === 'guild_full', JSON.stringify(seventeenth));
  const infoFull = await ac.call('lf_guild_info', { guildId: gFull });
  check('full guild sheet shows 16 members and cap 16', infoFull?.guild?.memberCount === 16 && infoFull?.guild?.maxMembers === 16,
    JSON.stringify({ count: infoFull?.guild?.memberCount, max: infoFull?.guild?.maxMembers }));

  // cleanup: the 15 fillers leave through their own clients, then the founder leaves (disband)
  let left = 0;
  for (const cl of fillerClients) {
    const l = await cl.call('lf_guild_leave', { guildId: gFull });
    if (l?.ok === true) left++;
  }
  check('cleanup: 15 fillers left the full guild', left === 15, `left=${left}`);
  const lastLeave = await ac.call('lf_guild_leave', { guildId: gFull });
  check('cleanup: full guild disbanded by its founder', lastLeave?.ok === true && lastLeave?.disbanded === true,
    JSON.stringify(lastLeave));
  const finalList = await dc.call('lf_guild_list', {});
  const leftover = (finalList?.guilds ?? []).filter((g) => g.guildId.indexOf(runId) >= 0);
  check('no test guilds left behind', leftover.length === 0, JSON.stringify(leftover));

  // --- 10. guild mutation RPCs share the per-account rate limit (120 / 60 s) -----------------
  // A fresh account: a well-formed kick for a guild that does not exist answers guild_not_found
  // until the shared bucket trips, then rate_limited. Reads (lf_guild_my) stay unlimited.
  const spammer = await authenticate(`guild-spam-${runId}@livingfrontier.local`);
  const sp = await RpcClient.connect(spammer.token);
  let limited = 0;
  let firstLimitedAt = -1;
  let unexpectedSpam = null;
  for (let i = 1; i <= 125; i++) {
    const r = await sp.call('lf_guild_kick', { guildId: 'gld_missing_' + runId, targetUserId: 'nobody' });
    if (r?.ok === false && r?.error === 'guild_not_found') {
      if (firstLimitedAt >= 0) { unexpectedSpam = { i, r }; break; }
    } else if (r?.ok === false && r?.error === 'rate_limited') {
      limited++;
      if (firstLimitedAt < 0) firstLimitedAt = i;
    } else {
      unexpectedSpam = { i, r };
      break;
    }
  }
  check('first 120 guild mutation calls are processed (guild_not_found)',
    firstLimitedAt === 121, `firstLimitedAt=${firstLimitedAt} unexpected=${JSON.stringify(unexpectedSpam)}`);
  check('after 120 guild mutations the account is rate limited', limited === 5, `limited=${limited}`);
  const otherMy = await dc.call('lf_guild_my', {});
  check('rate limit is per account and guild reads stay unlimited',
    otherMy?.ok === true && otherMy?.inGuild === false, JSON.stringify(otherMy));
  sp.close();

  for (const cl of fillerClients) cl.close();
  ac.close();
  bc.close();
  cc.close();
  dc.close();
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
