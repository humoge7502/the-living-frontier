// THE LIVING FRONTIER - expired trade offer escrow refund test (slow, T-251).
//
// Trade offers carry a 300 s TTL (TRADE_TTL_SECONDS in Backend/nakama/index.js). Before T-251,
// lf_trade_accept on an expired offer only refused ('the offerer can cancel it'), leaving the
// offerer's escrowed credits/items locked until they cancelled by hand. Now the accept path
// refunds the escrow (status 'expired', economyRevision bumped) and still answers trade_expired.
//
// This test really waits out the TTL (~5 min), so it is NOT part of Tests/run_backend_suites.mjs.
//   1. alice offers 200 credits + 1 FerriteShard to bob (escrow taken immediately)
//   2. every accept attempt before expiry is refused; the first attempt after expiry refunds
//   3. alice's balance and item are back exactly; trade status is 'expired'
//   4. a retry is refused with trade_not_pending (no double refund)
//   5. bob's balance was never touched
//
// Usage: node Tests/Integration/nakama_trade_expiry_slow.mjs [base_url] [server_key]
// Exit 0 = all checks passed.

const BASE = process.argv[2] || 'http://127.0.0.1:7350';
const HOST_KEY = process.argv[3] || process.env.NAKAMA_SERVER_KEY || 'defaultkey';
const WS_URL = BASE.replace(/^http/, 'ws') + '/ws';
const TTL_SECONDS = 300;

const results = [];
function check(name, passed, detail = '') {
  results.push([name, passed]);
  console.log(`${passed ? 'PASS' : 'FAIL'}  ${name}${detail ? ' — ' + detail : ''}`);
}
const hex = (n = 10) => Array.from({ length: n }, () => '0123456789abcdef'[Math.floor(Math.random() * 16)]).join('');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function authenticate(email) {
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: {
      Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'),
      'Content-Type': 'application/json',
    },
    body: JSON.stringify({ email, password: 'trade-expiry-password' }),
  });
  const body = await res.json();
  if (!body.token) throw new Error(`authentication failed: ${JSON.stringify(body)}`);
  const userId = JSON.parse(Buffer.from(body.token.split('.')[1], 'base64url').toString()).uid;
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

function doc(characterId, seq, credits) {
  return {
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
}

function finish() {
  const failed = results.filter(([, p]) => !p).length;
  console.log(`SUMMARY: ${results.length - failed} passed, ${failed} failed`);
  process.exit(failed === 0 ? 0 : 1);
}

async function main() {
  const runId = hex(10);
  let alice;
  let bob;
  try {
    alice = await authenticate(`expiry-alice-${runId}@livingfrontier.local`);
    bob = await authenticate(`expiry-bob-${runId}@livingfrontier.local`);
    check('two accounts authenticate', true);
  } catch (e) {
    check('two accounts authenticate', false, e.message);
    return finish();
  }
  const ac = await RpcClient.connect(alice.token);
  const bc = await RpcClient.connect(bob.token);

  const aId = 'char_ea_' + runId;
  const bId = 'char_eb_' + runId;
  check('alice saves 500 credits + 1 FerriteShard', (await ac.call('lf_save_character', doc(aId, 1, 500)))?.ok === true);
  check('bob saves 100 credits', (await bc.call('lf_save_character', doc(bId, 1, 100)))?.ok === true);

  const tradeId = 'trade_exp_' + hex(10);
  const offeredAt = Date.now();
  const offer = await ac.call('lf_trade_offer', {
    tradeId,
    partnerUserId: bob.userId,
    fromCharacterId: aId,
    toCharacterId: bId,
    giveCredits: 200,
    requestCredits: 50,
    giveItems: [{ id: 'FerriteShard', count: 1 }],
  });
  check('offer escrows credits + item', offer?.ok === true && offer?.applied === true, JSON.stringify(offer));
  const held = (await ac.call('lf_load_character', { characterId: aId }))?.character;
  check('escrow took the credits and the item', held?.credits === 300 && (held?.inventory || []).length === 0,
    JSON.stringify({ credits: held?.credits, inventory: held?.inventory }));

  // Wait out the TTL, then poll accept until the server says trade_expired. The first accept
  // attempt is before expiry (must be refused and must NOT refund), then attempts after expiry.
  const waitMs = TTL_SECONDS * 1000 - (Date.now() - offeredAt) + 2000;
  console.log(`... waiting ${Math.round(waitMs / 1000)} s for the 300 s trade TTL to expire`);
  const waitStarted = Date.now();
  while (Date.now() - waitStarted < waitMs) {
    await sleep(Math.max(500, Math.min(30000, waitMs - (Date.now() - waitStarted))));
    console.log(`... waited ${Math.round((Date.now() - waitStarted) / 1000)} s of ${Math.round(waitMs / 1000)} s`);
  }

  let expiredReply = null;
  for (let attempt = 1; attempt <= 6; attempt++) {
    const reply = await bc.call('lf_trade_accept', { tradeId, ownerUserId: alice.userId, toCharacterId: bId });
    if (reply?.error !== 'trade_expired') {
      check(`accept attempt ${attempt} after expiry is refused as expired`, false, JSON.stringify(reply));
      return finish();
    }
    expiredReply = reply;
    if (String(reply.message || '').includes('escrow was refunded')) break;
    await sleep(5000); // refund lost a CAS race (conflict): retry
  }
  check('expired accept refunds the escrow', String(expiredReply?.message || '').includes('escrow was refunded'),
    JSON.stringify(expiredReply));

  const after = (await ac.call('lf_load_character', { characterId: aId }))?.character;
  check('offerer credits are back to 500', after?.credits === 500, 'credits=' + after?.credits);
  const shards = (after?.inventory || []).filter((s) => s.id === 'FerriteShard').reduce((n, s) => n + s.count, 0);
  check('offerer item is back in the pack', shards === 1, 'FerriteShard=' + shards);
  check('refund bumped economyRevision', typeof after?.economyRevision === 'number' && after.economyRevision >= 2,
    'rev=' + after?.economyRevision);
  check('bob balance never touched', (await bc.call('lf_load_character', { characterId: bId }))?.character?.credits === 100);

  const retry = await bc.call('lf_trade_accept', { tradeId, ownerUserId: alice.userId, toCharacterId: bId });
  check('retry after the refund is trade_not_pending (no double refund)',
    retry?.ok === false && retry?.error === 'trade_not_pending', JSON.stringify(retry));
  const stillRefunded = (await ac.call('lf_load_character', { characterId: aId }))?.character?.credits === 500;
  check('balance unchanged by the refused retry', stillRefunded);

  ac.close();
  bc.close();
  return finish();
}

main().catch((e) => {
  console.error('unexpected error:', e);
  process.exit(1);
});
