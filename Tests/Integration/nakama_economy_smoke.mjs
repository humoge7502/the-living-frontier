// THE LIVING FRONTIER - credit transfer / economy integrity test.
//
// Exercises the server-authoritative credit ledger over the same realtime-socket transport the
// game client uses. The point of these checks is that a client cannot mint or duplicate currency:
//
//   1. a character saves with a bounded credit balance
//   2. an out-of-range balance is rejected outright
//   3. a transfer moves credits atomically and both balances land
//   4. replaying the same idempotency key does NOT move credits twice
//   5. an over-budget transfer is refused and changes nothing
//   6. a transfer to a character that does not exist is refused
//   7. a self-transfer is refused
//   8. the ledger survives a Nakama restart with the balances intact
//
// Usage: node Tests/Integration/nakama_economy_smoke.mjs [base_url] [server_key]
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
    body: JSON.stringify({ email, password: 'economy-smoke-password' }),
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
          resolve(entry.resolve({ transportError: msg.error }));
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

async function balance(client, id) {
  const r = await client.call('lf_load_character', { characterId: id });
  return r?.character?.credits ?? null;
}

async function main() {
  const runId = hex(10);
  let token;
  try {
    token = await authenticate(`economy-${runId}@livingfrontier.local`);
    check('authenticate', true);
  } catch (e) {
    check('authenticate', false, e.message);
    return finish();
  }

  const client = await RpcClient.connect(token);

  const alice = 'char_a_' + runId;
  const bob = 'char_b_' + runId;

  const s1 = await client.call('lf_save_character', doc(alice, 1, 500));
  check('character saves with a credit balance', s1?.ok === true && s1?.applied === true, JSON.stringify(s1));
  check('stored balance reads back', (await balance(client, alice)) === 500);

  const s2 = await client.call('lf_save_character', doc(bob, 1, 100));
  check('second character saves', s2?.ok === true, JSON.stringify(s2));

  // A hostile document must not be able to invent a balance beyond the bound.
  const hostile = await client.call('lf_save_character', { ...doc(alice, 2, 1), credits: 9e12 });
  check('out-of-range balance rejected', hostile?.ok === false && hostile?.error === 'invalid_credits', JSON.stringify(hostile));

  const negative = await client.call('lf_save_character', { ...doc(alice, 2, 1), credits: -50 });
  check('negative balance rejected', negative?.ok === false && negative?.error === 'invalid_credits', JSON.stringify(negative));

  // The transfer itself: one atomic step, both sides move.
  const key = 'xfer-' + hex(12);
  const t1 = await client.call('lf_transfer_credits', {
    fromCharacterId: alice,
    toCharacterId: bob,
    amount: 200,
    idempotencyKey: key,
  });
  check(
    'transfer applies atomically',
    t1?.ok === true && t1?.applied === true && t1?.fromBalance === 300 && t1?.toBalance === 300,
    JSON.stringify(t1),
  );
  check('sender balance after transfer', (await balance(client, alice)) === 300);
  check('recipient balance after transfer', (await balance(client, bob)) === 300);

  // Replaying the same key must be a no-op, not a second 200 credits.
  const replay = await client.call('lf_transfer_credits', {
    fromCharacterId: alice,
    toCharacterId: bob,
    amount: 200,
    idempotencyKey: key,
  });
  check(
    'replayed transfer is not applied twice',
    replay?.ok === true && replay?.applied === false && replay?.duplicate === true,
    JSON.stringify(replay),
  );
  check('sender unchanged after replay', (await balance(client, alice)) === 300);
  check('recipient unchanged after replay', (await balance(client, bob)) === 300);

  // Over-budget must be refused and must not partially apply.
  const tooMuch = await client.call('lf_transfer_credits', {
    fromCharacterId: alice,
    toCharacterId: bob,
    amount: 100000,
    idempotencyKey: 'xfer-' + hex(12),
  });
  check('over-budget transfer refused', tooMuch?.ok === false && tooMuch?.error === 'insufficient_credits', JSON.stringify(tooMuch));
  check('sender intact after refusal', (await balance(client, alice)) === 300);
  check('recipient intact after refusal', (await balance(client, bob)) === 300);

  const missing = await client.call('lf_transfer_credits', {
    fromCharacterId: alice,
    toCharacterId: 'char_nope_' + runId,
    amount: 10,
    idempotencyKey: 'xfer-' + hex(12),
  });
  check('transfer to unknown character refused', missing?.ok === false && missing?.error === 'character_not_found', JSON.stringify(missing));

  const self = await client.call('lf_transfer_credits', {
    fromCharacterId: alice,
    toCharacterId: alice,
    amount: 10,
    idempotencyKey: 'xfer-' + hex(12),
  });
  check('self-transfer refused', self?.ok === false && self?.error === 'same_character', JSON.stringify(self));

  const badAmount = await client.call('lf_transfer_credits', {
    fromCharacterId: alice,
    toCharacterId: bob,
    amount: -5,
    idempotencyKey: 'xfer-' + hex(12),
  });
  check('negative amount refused', badAmount?.ok === false && badAmount?.error === 'invalid_amount', JSON.stringify(badAmount));

  client.close();

  // Persisted for the restart check in the companion step.
  console.log(`\nCHARACTERS: ${alice} ${bob}`);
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
