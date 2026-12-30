// THE LIVING FRONTIER - Frontier Exchange (player market) smoke test.
//
// Exercises the persistent market over the realtime socket with four throwaway accounts:
// seller (lists items), buyer (buys), bystander (cannot pay / cannot cancel), buyer2 (full pack)
// and buyer3 (races buyer for the same listing).
//
//   1. listing escrows the stack out of the seller's character immediately
//   2. a listingId replay is a no-op (no second escrow)
//   3. listing bumps economyRevision -> a stale save is refused (economy_conflict)
//   4. listing more than held / invalid payloads are refused and nothing moves
//   5. browse shows open listings, cheapest first, filterable by itemId
//   6. a seller cannot buy their own listing
//   7. a buyer who cannot pay is refused and the listing stays open
//   8. a buyer whose pack is full is refused and the listing stays open
//   9. a successful buy is atomic: buyer debited + item delivered, seller credited, listing sold
//  10. stale saves after a buy/cancel are refused for both characters
//  11. a sold listing cannot be bought again and leaves browse
//  12. only the seller can cancel; cancelling refunds the stack; a cancelled listing is closed
//  13. two concurrent buyers cannot both buy the same listing, and items are conserved
//  14. lf_market_my_listings returns the caller's own open/sold/cancelled listings
//  15. economy RPC rate limit: after 120 requests in a 60 s window one account gets
//      {ok:false, error:'rate_limited'} on further economy calls while another account is unaffected
//
// Usage: node Tests/Integration/nakama_market_smoke.mjs [base_url] [server_key]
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
    body: JSON.stringify({ email, password: 'market-smoke-password' }),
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

function doc(characterId, seq, credits, inventory = [{ id: 'FerriteShard', count: 10 }]) {
  return {
    characterId,
    idempotencyKey: 'key-' + hex(12),
    seq,
    name: 'Merchant',
    level: 1,
    xp: 0,
    credits,
    hasScanner: false,
    position: { x: 0, y: 0, z: 100 },
    inventory,
  };
}

async function charOf(client, id) {
  const r = await client.call('lf_load_character', { characterId: id });
  return r?.character ?? null;
}

async function invOf(client, id) {
  const c = await charOf(client, id);
  const map = {};
  for (const s of c?.inventory ?? []) map[s.id] = s.count;
  return map;
}

async function creditsOf(client, id) {
  const c = await charOf(client, id);
  return c?.credits ?? null;
}

async function main() {
  const runId = hex(10);
  let seller;
  let buyer;
  let bystander;
  let buyer2;
  let buyer3;
  try {
    seller = await authenticate(`mkt-seller-${runId}@livingfrontier.local`);
    buyer = await authenticate(`mkt-buyer-${runId}@livingfrontier.local`);
    bystander = await authenticate(`mkt-bystander-${runId}@livingfrontier.local`);
    buyer2 = await authenticate(`mkt-fullpack-${runId}@livingfrontier.local`);
    buyer3 = await authenticate(`mkt-racer-${runId}@livingfrontier.local`);
    check('five accounts authenticate', true);
  } catch (e) {
    check('five accounts authenticate', false, e.message);
    return finish();
  }

  const sc = await RpcClient.connect(seller.token);
  const bc = await RpcClient.connect(buyer.token);
  const nc = await RpcClient.connect(bystander.token);
  const fc = await RpcClient.connect(buyer2.token);
  const rc = await RpcClient.connect(buyer3.token);

  const sId = 'char_s_' + runId;
  const bId = 'char_b_' + runId;
  const nId = 'char_n_' + runId;
  const fId = 'char_f_' + runId;
  const rId = 'char_r_' + runId;

  check('seller saves 0 credits + 10 FerriteShard',
    (await sc.call('lf_save_character', doc(sId, 1, 0)))?.ok === true);
  check('buyer saves 100 credits + 1 Crystal',
    (await bc.call('lf_save_character', doc(bId, 1, 100, [{ id: 'Crystal', count: 1 }])))?.ok === true);
  check('bystander saves 0 credits + 1 Crystal',
    (await nc.call('lf_save_character', doc(nId, 1, 0, [{ id: 'Crystal', count: 1 }])))?.ok === true);

  // Buyer2 carries a completely full pack (64 distinct stacks = MAX_INVENTORY_ENTRIES) and money.
  const fullPack = [];
  for (let i = 1; i <= 64; i++) fullPack.push({ id: 'PackItem' + String(i).padStart(2, '0'), count: 1 });
  check('buyer2 saves a full 64-stack pack + 200 credits',
    (await fc.call('lf_save_character', doc(fId, 1, 200, fullPack)))?.ok === true);
  check('buyer3 saves 100 credits + 1 Crystal',
    (await rc.call('lf_save_character', doc(rId, 1, 100, [{ id: 'Crystal', count: 1 }])))?.ok === true);

  // --- 1. listing escrows the stack immediately -------------------------------------------
  const l1 = 'lst_' + hex(12);
  const list1 = await sc.call('lf_market_list', {
    listingId: l1, characterId: sId, itemId: 'FerriteShard', count: 4, price: 25,
  });
  check('listing applies', list1?.ok === true && list1?.applied === true && list1?.status === 'open', JSON.stringify(list1));
  check('listing escrows 4 FerriteShard from the seller', (await invOf(sc, sId)).FerriteShard === 6);

  // --- 3. economyRevision bumped -> stale save refused ------------------------------------
  const staleAfterList = await sc.call('lf_save_character', doc(sId, 2, 0));
  check('stale save after listing is refused',
    staleAfterList?.ok === false && staleAfterList?.error === 'economy_conflict', JSON.stringify(staleAfterList));
  check('escrow survives the refused stale save', (await invOf(sc, sId)).FerriteShard === 6);
  const storedSeller = await charOf(sc, sId);
  check('listing bumped the seller economyRevision', storedSeller?.economyRevision === 1,
    'rev=' + storedSeller?.economyRevision);

  // --- 2. replay is a no-op ----------------------------------------------------------------
  const replay = await sc.call('lf_market_list', {
    listingId: l1, characterId: sId, itemId: 'FerriteShard', count: 4, price: 25,
  });
  check('replayed listingId is a no-op',
    replay?.ok === true && replay?.duplicate === true, JSON.stringify(replay));
  check('no second escrow after replay', (await invOf(sc, sId)).FerriteShard === 6);

  // --- 4. refusals and validation ----------------------------------------------------------
  const tooMany = await sc.call('lf_market_list', {
    listingId: 'lst_' + hex(12), characterId: sId, itemId: 'FerriteShard', count: 999, price: 10,
  });
  check('listing more than held refused',
    tooMany?.ok === false && tooMany?.error === 'insufficient_items', JSON.stringify(tooMany));
  check('inventory unchanged after refused listing', (await invOf(sc, sId)).FerriteShard === 6);

  const zeroCount = await sc.call('lf_market_list', {
    listingId: 'lst_' + hex(12), characterId: sId, itemId: 'FerriteShard', count: 0, price: 10,
  });
  check('count 0 refused', zeroCount?.ok === false && zeroCount?.error === 'invalid_count', JSON.stringify(zeroCount));
  const zeroPrice = await sc.call('lf_market_list', {
    listingId: 'lst_' + hex(12), characterId: sId, itemId: 'FerriteShard', count: 1, price: 0,
  });
  check('price 0 refused', zeroPrice?.ok === false && zeroPrice?.error === 'invalid_price', JSON.stringify(zeroPrice));
  const badItem = await sc.call('lf_market_list', {
    listingId: 'lst_' + hex(12), characterId: sId, itemId: 'not an id!', count: 1, price: 5,
  });
  check('unsafe itemId refused', badItem?.ok === false && badItem?.error === 'invalid_item_id', JSON.stringify(badItem));
  const badChar = await sc.call('lf_market_list', {
    listingId: 'lst_' + hex(12), characterId: 'char_missing_' + runId, itemId: 'FerriteShard', count: 1, price: 5,
  });
  check('unknown character refused',
    badChar?.ok === false && badChar?.error === 'character_not_found', JSON.stringify(badChar));
  const badLimit = await bc.call('lf_market_browse', { limit: 0 });
  check('browse limit 0 refused', badLimit?.ok === false && badLimit?.error === 'invalid_limit', JSON.stringify(badLimit));

  // --- 5. browse ---------------------------------------------------------------------------
  const browseAll = await bc.call('lf_market_browse', { limit: 50 });
  const seen1 = (browseAll?.listings ?? []).find((l) => l.listingId === l1);
  check('browse lists the open listing',
    browseAll?.ok === true && !!seen1 && seen1.price === 25 && seen1.count === 4 &&
    seen1.itemId === 'FerriteShard' && seen1.sellerUserId === seller.userId, JSON.stringify(seen1));
  const browseFilter = await bc.call('lf_market_browse', { itemId: 'FerriteShard', limit: 50 });
  check('browse item filter includes it', (browseFilter?.listings ?? []).some((l) => l.listingId === l1));
  const browseOther = await bc.call('lf_market_browse', { itemId: 'NoSuchItem_' + runId, limit: 50 });
  check('browse item filter excludes it',
    browseOther?.ok === true && !(browseOther?.listings ?? []).some((l) => l.listingId === l1));

  // --- 6. seller cannot buy their own listing ---------------------------------------------
  const selfBuy = await sc.call('lf_market_buy', {
    listingId: l1, sellerUserId: seller.userId, buyerCharacterId: sId,
  });
  check('seller cannot buy own listing', selfBuy?.ok === false && selfBuy?.error === 'same_account', JSON.stringify(selfBuy));
  check('listing still open after refused self-buy', (await invOf(sc, sId)).FerriteShard === 6);

  // --- 7. buyer who cannot pay ------------------------------------------------------------
  const broke = await nc.call('lf_market_buy', {
    listingId: l1, sellerUserId: seller.userId, buyerCharacterId: nId,
  });
  check('buyer without credits refused',
    broke?.ok === false && broke?.error === 'insufficient_credits', JSON.stringify(broke));
  check('bystander inventory unchanged', (await invOf(nc, nId)).Crystal === 1 && (await invOf(nc, nId)).FerriteShard === undefined);

  // --- 8. buyer with a full pack ----------------------------------------------------------
  const lFull = 'lst_' + hex(12);
  check('seller lists a LumenSeed stack for the full-pack test',
    (await sc.call('lf_market_list', {
      listingId: lFull, characterId: sId, itemId: 'LumenSeed', count: 1, price: 5,
    }))?.ok === false); // seller does not hold LumenSeed -> refused; nothing should move
  check('inventory untouched after LumenSeed refusal', (await invOf(sc, sId)).FerriteShard === 6);

  // Give the seller a LumenSeed stack via a fresh save carrying the current revision, then list it.
  const sellerNow = await charOf(sc, sId);
  const sInv = (sellerNow?.inventory ?? []).map((e) => ({ id: e.id, count: e.count }));
  sInv.push({ id: 'LumenSeed', count: 3 });
  check('seller saves a LumenSeed stack at current revision',
    (await sc.call('lf_save_character', {
      ...doc(sId, 3, sellerNow?.credits ?? 0, sInv),
      economyRevision: sellerNow?.economyRevision,
    }))?.ok === true);
  check('seller lists 1 LumenSeed at price 5',
    (await sc.call('lf_market_list', {
      listingId: lFull, characterId: sId, itemId: 'LumenSeed', count: 1, price: 5,
    }))?.ok === true);
  const fullRefused = await fc.call('lf_market_buy', {
    listingId: lFull, sellerUserId: seller.userId, buyerCharacterId: fId,
  });
  check('buyer with a full pack refused',
    fullRefused?.ok === false && fullRefused?.error === 'inventory_full', JSON.stringify(fullRefused));
  check('full-pack buyer credits unchanged', (await creditsOf(fc, fId)) === 200);

  // --- 9. successful buy -------------------------------------------------------------------
  const buy1 = await bc.call('lf_market_buy', {
    listingId: l1, sellerUserId: seller.userId, buyerCharacterId: bId,
  });
  check('buy applies atomically',
    buy1?.ok === true && buy1?.status === 'sold' && buy1?.buyerBalance === 75 &&
    buy1?.price === 25 && buy1?.count === 4, JSON.stringify(buy1));
  check('buyer balance is 75', (await creditsOf(bc, bId)) === 75);
  const bInv = await invOf(bc, bId);
  check('buyer received 4 FerriteShard and kept the Crystal', bInv.FerriteShard === 4 && bInv.Crystal === 1, JSON.stringify(bInv));
  check('seller was paid 25 credits', (await creditsOf(sc, sId)) === 25);

  // --- 10. stale saves after the buy are refused for both characters -----------------------
  const staleBuyer = await bc.call('lf_save_character', doc(bId, 2, 100, [{ id: 'Crystal', count: 1 }]));
  check('buyer stale save after buy refused',
    staleBuyer?.ok === false && staleBuyer?.error === 'economy_conflict', JSON.stringify(staleBuyer));
  check('buyer balance stays 75', (await creditsOf(bc, bId)) === 75);
  const staleSeller = await sc.call('lf_save_character', doc(sId, 4, 0, [{ id: 'FerriteShard', count: 6 }]));
  check('seller stale save after sale refused',
    staleSeller?.ok === false && staleSeller?.error === 'economy_conflict', JSON.stringify(staleSeller));
  check('seller balance stays 25', (await creditsOf(sc, sId)) === 25);

  // --- 11. sold listing cannot be bought again ---------------------------------------------
  const buyAgain = await rc.call('lf_market_buy', {
    listingId: l1, sellerUserId: seller.userId, buyerCharacterId: rId,
  });
  check('sold listing cannot be bought again',
    buyAgain?.ok === false && buyAgain?.error === 'listing_not_open', JSON.stringify(buyAgain));
  const browseAfter = await bc.call('lf_market_browse', { itemId: 'FerriteShard', limit: 50 });
  check('sold listing leaves browse',
    !(browseAfter?.listings ?? []).some((l) => l.listingId === l1));
  const buyMissing = await rc.call('lf_market_buy', {
    listingId: 'lst_missing_' + runId, sellerUserId: seller.userId, buyerCharacterId: rId,
  });
  check('unknown listing refused',
    buyMissing?.ok === false && buyMissing?.error === 'listing_not_found', JSON.stringify(buyMissing));

  // --- 12. cancel: only the seller, refunds the stack --------------------------------------
  const l2 = 'lst_' + hex(12);
  check('seller lists 2 FerriteShard at price 10',
    (await sc.call('lf_market_list', {
      listingId: l2, characterId: sId, itemId: 'FerriteShard', count: 2, price: 10,
    }))?.ok === true);
  check('seller FerriteShard escrowed to 4', (await invOf(sc, sId)).FerriteShard === 4);
  const notSeller = await bc.call('lf_market_cancel', { listingId: l2, sellerUserId: seller.userId });
  check('non-seller cannot cancel', notSeller?.ok === false && notSeller?.error === 'not_seller', JSON.stringify(notSeller));
  check('listing still open after refused cancel', (await invOf(sc, sId)).FerriteShard === 4);
  const cancel1 = await sc.call('lf_market_cancel', { listingId: l2, sellerUserId: seller.userId });
  check('seller cancels and is refunded 2',
    cancel1?.ok === true && cancel1?.status === 'cancelled' && cancel1?.refunded === 2, JSON.stringify(cancel1));
  check('seller FerriteShard refunded to 6', (await invOf(sc, sId)).FerriteShard === 6);
  const cancelAgain = await sc.call('lf_market_cancel', { listingId: l2, sellerUserId: seller.userId });
  check('cancelled listing cannot be cancelled again',
    cancelAgain?.ok === false && cancelAgain?.error === 'listing_not_open', JSON.stringify(cancelAgain));

  // --- 14. my listings ---------------------------------------------------------------------
  const mine = await sc.call('lf_market_my_listings', {});
  const mineById = {};
  for (const l of mine?.listings ?? []) mineById[l.listingId] = l;
  check('seller my-listings shows the sold and cancelled records',
    mine?.ok === true && mineById[l1]?.status === 'sold' && mineById[l2]?.status === 'cancelled' &&
    mineById[l1]?.buyerUserId === buyer.userId, JSON.stringify({ l1: mineById[l1], l2: mineById[l2] }));

  // --- 13. two concurrent buyers race for one listing --------------------------------------
  const l3 = 'lst_' + hex(12);
  check('seller lists 2 FerriteShard at price 10 for the race',
    (await sc.call('lf_market_list', {
      listingId: l3, characterId: sId, itemId: 'FerriteShard', count: 2, price: 10,
    }))?.ok === true);
  const [raceA, raceB] = await Promise.all([
    bc.call('lf_market_buy', { listingId: l3, sellerUserId: seller.userId, buyerCharacterId: bId }),
    rc.call('lf_market_buy', { listingId: l3, sellerUserId: seller.userId, buyerCharacterId: rId }),
  ]);
  const winners = [raceA, raceB].filter((r) => r?.ok === true).length;
  const losers = [raceA, raceB].filter((r) => r?.ok === false &&
    (r.error === 'listing_not_open' || r.error === 'conflict')).length;
  check('exactly one concurrent buyer wins', winners === 1 && losers === 1,
    JSON.stringify({ raceA, raceB }));

  // Conservation: 10 FerriteShard were saved by the seller and none were minted or destroyed.
  const holdings = [
    (await invOf(sc, sId)).FerriteShard ?? 0,
    (await invOf(bc, bId)).FerriteShard ?? 0,
    (await invOf(nc, nId)).FerriteShard ?? 0,
    (await invOf(fc, fId)).FerriteShard ?? 0,
    (await invOf(rc, rId)).FerriteShard ?? 0,
  ];
  const total = holdings.reduce((a, b) => a + b, 0);
  check('FerriteShard is conserved across the race (10 total)', total === 10, JSON.stringify(holdings));

  // Credits conservation across seller + buyers: seller started 0, buyers 100 + 100 (+200 full pack).
  const creditTotal =
    (await creditsOf(sc, sId)) + (await creditsOf(bc, bId)) + (await creditsOf(nc, nId)) +
    (await creditsOf(fc, fId)) + (await creditsOf(rc, rId));
  check('credits are conserved across all accounts (400 total)', creditTotal === 400, 'total=' + creditTotal);

  // The failed LumenSeed listing is still open (buyer2 could not hold it) — clean it up.
  const cancelLumen = await sc.call('lf_market_cancel', { listingId: lFull, sellerUserId: seller.userId });
  check('open LumenSeed listing cancels cleanly',
    cancelLumen?.ok === true && cancelLumen?.status === 'cancelled', JSON.stringify(cancelLumen));
  check('seller LumenSeed stack refunded', (await invOf(sc, sId)).LumenSeed === 3);

  // --- 15. economy RPC rate limit (120 requests / 60 s per account) ------------------------
  // A fresh account so its bucket starts empty; browse is the cheapest economy RPC to spam.
  const spammer = await authenticate(`mkt-spam-${runId}@livingfrontier.local`);
  const sp = await RpcClient.connect(spammer.token);
  let allowed = 0;
  let limited = 0;
  let firstLimitedAt = -1;
  let unexpected = null;
  for (let i = 1; i <= 125; i++) {
    const r = await sp.call('lf_market_browse', { limit: 5 });
    if (r?.ok === true) {
      allowed++;
      if (limited > 0) { unexpected = { i, r }; break; } // allowed again inside the window
    } else if (r?.ok === false && r?.error === 'rate_limited') {
      limited++;
      if (firstLimitedAt < 0) firstLimitedAt = i;
    } else {
      unexpected = { i, r };
      break;
    }
  }
  check('first 120 economy requests in the window are allowed', allowed === 120 && firstLimitedAt === 121,
    `allowed=${allowed} firstLimitedAt=${firstLimitedAt} unexpected=${JSON.stringify(unexpected)}`);
  check('after 120 economy requests the account is rate limited', limited === 5,
    `limited=${limited} (calls 121-125)`);
  const otherBrowse = await nc.call('lf_market_browse', { limit: 5 });
  check('rate limit is per account (another account still browses)', otherBrowse?.ok === true,
    JSON.stringify(otherBrowse).slice(0, 120));
  sp.close();

  sc.close();
  bc.close();
  nc.close();
  fc.close();
  rc.close();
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
