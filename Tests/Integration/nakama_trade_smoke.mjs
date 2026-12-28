// THE LIVING FRONTIER - two-party credit trading escrow test.
//
// Exercises the hold-and-confirm escrow over the realtime socket with THREE distinct accounts:
// alice (the offerer), bob (the counterparty) and carol (an interloper).
//
//   1. an offer escrows the offerer's credits immediately (balance drops by the offered amount)
//   2. re-sending the same offer (same tradeId) does not escrow twice
//   3. the named counterparty accepts; one atomic step moves both sides' credits
//   4. an accepted trade cannot be accepted or cancelled again
//   5. cancelling a pending offer refunds the escrow
//   6. an offer the offerer cannot cover is refused and nothing moves
//   7. a third account cannot accept someone else's trade
//   8. an offer to your own account is refused (that is lf_transfer_credits' job)
//   9. the counterparty accepting with the wrong character is refused
//  10. a counterparty that cannot pay the requested amount is refused and the escrow stays held
//  11. the trade record and the balances survive a Nakama restart (checked by the caller)
//  12. a save built before an offer/accept/cancel is refused with economy_conflict and cannot
//      overwrite the escrow, payout or refund with the stale balance (money-creation guard)
//
// Usage: node Tests/Integration/nakama_trade_smoke.mjs [base_url] [server_key]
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

async function authenticate(email) {
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: {
      Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'),
      'Content-Type': 'application/json',
    },
    body: JSON.stringify({ email, password: 'trade-smoke-password' }),
  });
  const body = await res.json();
  if (!body.token) throw new Error(`authentication failed: ${JSON.stringify(body)}`);

  // The session response has no user_id field (only token / refresh_token / created); the
  // account id is the `uid` claim inside the JWT payload.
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
          resolve({ transportError: msg.error });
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

function doc(characterId, seq, credits, economyRevision) {
  const d = {
    characterId,
    idempotencyKey: 'key-' + hex(12),
    seq,
    name: 'Trader',
    level: 1,
    xp: 0,
    credits,
    hasScanner: false,
    position: { x: 0, y: 0, z: 100 },
    inventory: [{ id: 'FerriteShard', count: 1 }],
  };
  if (economyRevision !== undefined) d.economyRevision = economyRevision;
  return d;
}

async function balance(client, id) {
  const r = await client.call('lf_load_character', { characterId: id });
  return r?.character?.credits ?? null;
}

async function main() {
  const runId = hex(10);
  let alice;
  let bob;
  let carol;
  try {
    alice = await authenticate(`trade-alice-${runId}@livingfrontier.local`);
    bob = await authenticate(`trade-bob-${runId}@livingfrontier.local`);
    carol = await authenticate(`trade-carol-${runId}@livingfrontier.local`);
    check('three accounts authenticate', true);
  } catch (e) {
    check('three accounts authenticate', false, e.message);
    return finish();
  }

  const ac = await RpcClient.connect(alice.token);
  const bc = await RpcClient.connect(bob.token);
  const cc = await RpcClient.connect(carol.token);

  const aId = 'char_a_' + runId;
  const bId = 'char_b_' + runId;
  const cId = 'char_c_' + runId;

  check('alice saves 500 credits', (await ac.call('lf_save_character', doc(aId, 1, 500)))?.ok === true);
  check('bob saves 100 credits', (await bc.call('lf_save_character', doc(bId, 1, 100)))?.ok === true);
  check('carol saves 50 credits', (await cc.call('lf_save_character', doc(cId, 1, 50)))?.ok === true);

  // --- 1. offer escrows the offered credits immediately --------------------------------
  const tradeId = 'trade_' + hex(12);
  const offer = await ac.call('lf_trade_offer', {
    tradeId,
    partnerUserId: bob.userId,
    fromCharacterId: aId,
    toCharacterId: bId,
    giveCredits: 200,
    requestCredits: 50,
  });
  check('offer applies and escrows', offer?.ok === true && offer?.applied === true, JSON.stringify(offer));
  check('offerer balance drops by the escrow', (await balance(ac, aId)) === 300);

  // --- 1b. a stale save cannot undo the escrow (KI-034 money-creation regression) ----
  // An autosave built before the offer still carries the pre-offer balance and revision 0.
  // Without the guard it passed the seq check and wrote 500 back, so the accept below paid
  // bob 200 out of an escrow that had already been refunded into alice's balance.
  const staleAfterOffer = await ac.call('lf_save_character', doc(aId, 2, 500));
  check('stale save after offer is refused',
    staleAfterOffer?.ok === false && staleAfterOffer?.error === 'economy_conflict', JSON.stringify(staleAfterOffer));
  check('escrow survives the refused stale save', (await balance(ac, aId)) === 300);
  const storedA = (await ac.call('lf_load_character', { characterId: aId }))?.character;
  check('stored economy revision was bumped by the offer', storedA?.economyRevision === 1,
    'rev=' + storedA?.economyRevision);
  const freshSave = await ac.call('lf_save_character', doc(aId, 2, 300, 1));
  check('save carrying the current revision is accepted', freshSave?.ok === true, JSON.stringify(freshSave));
  check('balance still 300 after the current-revision save', (await balance(ac, aId)) === 300);
  const staleSeqSave = await ac.call('lf_save_character', doc(aId, 2, 300, 1));
  check('reused sequence is still refused', staleSeqSave?.ok === false && staleSeqSave?.error === 'stale_sequence',
    JSON.stringify(staleSeqSave));

  // --- 2. replaying the same offer does not escrow twice ------------------------------
  const replay = await ac.call('lf_trade_offer', {
    tradeId,
    partnerUserId: bob.userId,
    fromCharacterId: aId,
    toCharacterId: bId,
    giveCredits: 200,
    requestCredits: 50,
  });
  check('replayed offer is a no-op', replay?.ok === true && replay?.duplicate === true, JSON.stringify(replay));
  check('offerer balance unchanged after replay', (await balance(ac, aId)) === 300);

  // --- 7. a third account cannot accept -----------------------------------------------
  const interloper = await cc.call('lf_trade_accept', { tradeId, ownerUserId: alice.userId, toCharacterId: cId });
  check('third account cannot accept', interloper?.ok === false && interloper?.error === 'not_counterparty', JSON.stringify(interloper));

  // --- 9. the counterparty must use the named character ------------------------------
  const wrongChar = await bc.call('lf_trade_accept', { tradeId, ownerUserId: alice.userId, toCharacterId: cId });
  check('wrong character refused', wrongChar?.ok === false && wrongChar?.error === 'wrong_character', JSON.stringify(wrongChar));

  // --- 3. accept: one atomic step moves both sides ------------------------------------
  const accept = await bc.call('lf_trade_accept', { tradeId, ownerUserId: alice.userId, toCharacterId: bId });
  check(
    'accept applies atomically',
    accept?.ok === true && accept?.status === 'accepted' && accept?.fromBalance === 350 && accept?.toBalance === 250,
    JSON.stringify(accept),
  );
  check('alice balance after accept', (await balance(ac, aId)) === 350);
  check('bob balance after accept', (await balance(bc, bId)) === 250);

  // --- 3b. a save built before the accept cannot undo the settled trade -----------------
  const staleAfterAccept = await ac.call('lf_save_character', doc(aId, 3, 300, 1));
  check('offerer stale save after accept refused',
    staleAfterAccept?.ok === false && staleAfterAccept?.error === 'economy_conflict', JSON.stringify(staleAfterAccept));
  check('offerer balance stays 350 after refused stale save', (await balance(ac, aId)) === 350);
  const bobStaleAfterAccept = await bc.call('lf_save_character', doc(bId, 2, 100, 0));
  check('counterparty stale save after accept refused',
    bobStaleAfterAccept?.ok === false && bobStaleAfterAccept?.error === 'economy_conflict', JSON.stringify(bobStaleAfterAccept));
  check('counterparty balance stays 250 after refused stale save', (await balance(bc, bId)) === 250);

  // --- 4. an accepted trade cannot be accepted or cancelled again ----------------------
  const acceptAgain = await bc.call('lf_trade_accept', { tradeId, ownerUserId: alice.userId, toCharacterId: bId });
  check('accepted trade cannot be accepted again', acceptAgain?.ok === false && acceptAgain?.error === 'trade_not_pending', JSON.stringify(acceptAgain));
  const cancelAccepted = await ac.call('lf_trade_cancel', { tradeId, ownerUserId: alice.userId });
  check('accepted trade cannot be cancelled', cancelAccepted?.ok === false && cancelAccepted?.error === 'trade_not_pending', JSON.stringify(cancelAccepted));
  check('balances unchanged after refused replays', (await balance(ac, aId)) === 350 && (await balance(bc, bId)) === 250);

  // --- 5. cancel a pending offer refunds the escrow -----------------------------------
  const trade2 = 'trade_' + hex(12);
  check('second offer escrows', (await ac.call('lf_trade_offer', {
    tradeId: trade2,
    partnerUserId: bob.userId,
    fromCharacterId: aId,
    toCharacterId: bId,
    giveCredits: 100,
    requestCredits: 0,
  }))?.ok === true);
  check('alice balance after second escrow', (await balance(ac, aId)) === 250);
  const cancel = await ac.call('lf_trade_cancel', { tradeId: trade2, ownerUserId: alice.userId });
  check('cancel refunds the escrow', cancel?.ok === true && cancel?.status === 'cancelled' && cancel?.refunded === 100, JSON.stringify(cancel));
  check('alice balance restored after cancel', (await balance(ac, aId)) === 350);
  const staleAfterCancel = await ac.call('lf_save_character', doc(aId, 3, 250, 2));
  check('stale save after cancel refused',
    staleAfterCancel?.ok === false && staleAfterCancel?.error === 'economy_conflict', JSON.stringify(staleAfterCancel));
  check('balance stays 350 after refused stale save post-cancel', (await balance(ac, aId)) === 350);
  const badRev = await ac.call('lf_save_character', { ...doc(aId, 3, 350, 4), economyRevision: -1 });
  check('negative economy revision rejected',
    badRev?.ok === false && badRev?.error === 'invalid_economy_revision', JSON.stringify(badRev));

  // --- 6. an offer the offerer cannot cover is refused --------------------------------
  const broke = await ac.call('lf_trade_offer', {
    tradeId: 'trade_' + hex(12),
    partnerUserId: bob.userId,
    fromCharacterId: aId,
    toCharacterId: bId,
    giveCredits: 100000,
    requestCredits: 0,
  });
  check('over-budget offer refused', broke?.ok === false && broke?.error === 'insufficient_credits', JSON.stringify(broke));
  check('alice balance unchanged after refused offer', (await balance(ac, aId)) === 350);

  // --- 8. an offer to your own account is refused ---------------------------------------
  const selfOffer = await ac.call('lf_trade_offer', {
    tradeId: 'trade_' + hex(12),
    partnerUserId: alice.userId,
    fromCharacterId: aId,
    toCharacterId: aId,
    giveCredits: 1,
    requestCredits: 0,
  });
  check('offer to own account refused', selfOffer?.ok === false && selfOffer?.error === 'same_account', JSON.stringify(selfOffer));

  // --- 10. counterparty cannot pay: escrow stays held, trade stays pending -------------
  const trade3 = 'trade_' + hex(12);
  const demand = await bc.call('lf_trade_offer', {
    tradeId: trade3,
    partnerUserId: alice.userId,
    fromCharacterId: bId,
    toCharacterId: aId,
    giveCredits: 0,
    requestCredits: 1000000,
  });
  check('demand offer escrows zero and stays pending', demand?.ok === true, JSON.stringify(demand));
  const cannotPay = await ac.call('lf_trade_accept', { tradeId: trade3, ownerUserId: bob.userId, toCharacterId: aId });
  check('counterparty unable to pay is refused', cannotPay?.ok === false && cannotPay?.error === 'insufficient_credits', JSON.stringify(cannotPay));
  check('alice balance intact after refused accept', (await balance(ac, aId)) === 350);
  const cancel3 = await bc.call('lf_trade_cancel', { tradeId: trade3, ownerUserId: bob.userId });
  check('pending demand offer cancels cleanly', cancel3?.ok === true, JSON.stringify(cancel3));

  // --- empty trade ---------------------------------------------------------------------
  const empty = await ac.call('lf_trade_offer', {
    tradeId: 'trade_' + hex(12),
    partnerUserId: bob.userId,
    fromCharacterId: aId,
    toCharacterId: bId,
    giveCredits: 0,
    requestCredits: 0,
  });
  check('empty trade refused', empty?.ok === false && empty?.error === 'empty_trade', JSON.stringify(empty));

  // --- item escrow ----------------------------------------------------------------------
  const aItem = 'char_item_a_' + runId;
  const bItem = 'char_item_b_' + runId;
  const withInventory = (d, inv) => ({ ...d, inventory: inv });

  check('item character A saves', (await ac.call('lf_save_character',
    withInventory(doc(aItem, 1, 0), [{ id: 'FerriteShard', count: 10 }, { id: 'LumenSeed', count: 3 }])))?.ok === true);
  check('item character B saves', (await bc.call('lf_save_character',
    withInventory(doc(bItem, 1, 0), [{ id: 'Crystal', count: 4 }])))?.ok === true);

  const invOf = async (client, id) => {
    const r = await client.call('lf_load_character', { characterId: id });
    const map = {};
    for (const s of r?.character?.inventory ?? []) map[s.id] = s.count;
    return map;
  };

  const it1 = 'trade_item_' + hex(12);
  const iOffer = await ac.call('lf_trade_offer', {
    tradeId: it1,
    partnerUserId: bob.userId,
    fromCharacterId: aItem,
    toCharacterId: bItem,
    giveCredits: 0,
    requestCredits: 0,
    giveItems: [{ id: 'FerriteShard', count: 4 }],
    requestItems: [{ id: 'Crystal', count: 2 }],
  });
  check('item offer escrows the items', iOffer?.ok === true, JSON.stringify(iOffer));
  check('offerer items left after escrow', (await invOf(ac, aItem)).FerriteShard === 6);

  const iAccept = await bc.call('lf_trade_accept', { tradeId: it1, ownerUserId: alice.userId, toCharacterId: bItem });
  check('item accept applies', iAccept?.ok === true, JSON.stringify(iAccept));
  {
    const a = await invOf(ac, aItem);
    const b = await invOf(bc, bItem);
    check('offerer received requested items', a.Crystal === 2 && a.FerriteShard === 6, JSON.stringify(a));
    check('counterparty received offered items', b.FerriteShard === 4 && b.Crystal === 2, JSON.stringify(b));
  }

  // cancel refunds items
  const it2 = 'trade_item_' + hex(12);
  check('second item offer escrows', (await ac.call('lf_trade_offer', {
    tradeId: it2,
    partnerUserId: bob.userId,
    fromCharacterId: aItem,
    toCharacterId: bItem,
    giveCredits: 0,
    requestCredits: 0,
    giveItems: [{ id: 'LumenSeed', count: 3 }],
  }))?.ok === true);
  check('offerer LumenSeed escrowed', (await invOf(ac, aItem)).LumenSeed === undefined);
  check('item cancel refunds', (await ac.call('lf_trade_cancel', { tradeId: it2, ownerUserId: alice.userId }))?.ok === true);
  check('offerer LumenSeed refunded', (await invOf(ac, aItem)).LumenSeed === 3);

  // offer more items than held
  const iBroke = await ac.call('lf_trade_offer', {
    tradeId: 'trade_item_' + hex(12),
    partnerUserId: bob.userId,
    fromCharacterId: aItem,
    toCharacterId: bItem,
    giveCredits: 0,
    requestCredits: 0,
    giveItems: [{ id: 'FerriteShard', count: 1000 }],
  });
  check('offer of unheld items refused', iBroke?.ok === false && iBroke?.error === 'insufficient_items', JSON.stringify(iBroke));

  // counterparty lacks the requested item
  const it3 = 'trade_item_' + hex(12);
  check('offer requesting an unheld item is written', (await ac.call('lf_trade_offer', {
    tradeId: it3,
    partnerUserId: bob.userId,
    fromCharacterId: aItem,
    toCharacterId: bItem,
    giveCredits: 0,
    requestCredits: 0,
    requestItems: [{ id: 'Unobtainium', count: 1 }],
  }))?.ok === true);
  const iNoItem = await bc.call('lf_trade_accept', { tradeId: it3, ownerUserId: alice.userId, toCharacterId: bItem });
  check('counterparty lacking requested item refused', iNoItem?.ok === false && iNoItem?.error === 'insufficient_items', JSON.stringify(iNoItem));
  check('escrow still held after refused item accept', (await invOf(ac, aItem)).FerriteShard === 6);
  await ac.call('lf_trade_cancel', { tradeId: it3, ownerUserId: alice.userId });

  console.log(`\nTRADE_IDS: ${tradeId} ${trade2}`);
  ac.close();
  bc.close();
  cc.close();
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
