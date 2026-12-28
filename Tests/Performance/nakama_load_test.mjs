// THE LIVING FRONTIER - backend load probe (Nakama realtime RPC over WebSocket).
//
// The functional smoke suites prove correctness with a handful of users. This probe measures
// what the local dev stack does under concurrency: N authenticated users each open the same
// realtime WebSocket the game client uses and issue a number of `lf_health` RPCs.
//
// What this is NOT: it is not a game-server load test. It never runs Unreal, never joins a map,
// and does not claim "N player gameplay support". It measures only the Nakama control plane
// (authentication, socket, RPC dispatch) on this laptop's Docker stack.
//
// Usage:
//   node Tests/Performance/nakama_load_test.mjs [--users 25] [--calls 20] [--rpc lf_health]
//                                                [--base http://127.0.0.1:7350]
// Exit 0 only when every user connected and every RPC answered ok.
//
// The HTTP /v2/rpc gateway is unusable in the pinned Nakama 3.24.0 image (KI-019), so RPCs go
// through the realtime socket exactly like the game client and the other suites.

const args = process.argv.slice(2);
function arg(name, fallback) {
  const i = args.indexOf('--' + name);
  return i >= 0 && i + 1 < args.length ? args[i + 1] : fallback;
}
const USERS = parseInt(arg('users', '25'), 10);
const CALLS = parseInt(arg('calls', '20'), 10);
const RPC = arg('rpc', 'lf_health');
const BASE = arg('base', 'http://127.0.0.1:7350');
const HOST_KEY = process.env.NAKAMA_SERVER_KEY || 'defaultkey';
const WS_URL = BASE.replace(/^http/, 'ws') + '/ws';

const hex = (n = 10) => Array.from({ length: n }, () => '0123456789abcdef'[Math.floor(Math.random() * 16)]).join('');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function authenticate() {
  const email = `load-${hex(12)}@livingfrontier.local`;
  const started = performance.now();
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: {
      Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'),
      'Content-Type': 'application/json',
    },
    body: JSON.stringify({ email, password: 'load-test-password' }),
  });
  const body = await res.json();
  if (!body.token) throw new Error(`auth failed: ${JSON.stringify(body)}`);
  return { token: body.token, authMs: performance.now() - started };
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
      const client = new RpcClient(ws);
      ws.onmessage = (ev) => client._onMessage(ev);
      ws.onerror = () => reject(new Error('websocket error'));
      ws.onopen = () => resolve(client);
      setTimeout(() => reject(new Error('websocket connect timeout')), 15000);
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
      const { resolve, timer, t0 } = this.pending.get(msg.cid);
      clearTimeout(timer);
      this.pending.delete(msg.cid);
      let payload = msg.rpc?.payload ?? '{}';
      if (typeof payload === 'string') {
        try {
          payload = JSON.parse(payload);
        } catch {
          /* leave as string */
        }
      }
      resolve({ payload, transportError: msg.error, ms: performance.now() - t0 });
    }
  }

  call(id, payload) {
    const cid = `c${++this.seq}`;
    const t0 = performance.now();
    return new Promise((resolve) => {
      const timer = setTimeout(() => {
        this.pending.delete(cid);
        resolve({ transportError: 'timeout', ms: performance.now() - t0 });
      }, 15000);
      this.pending.set(cid, { resolve, timer, t0 });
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

function percentile(sorted, p) {
  if (sorted.length === 0) return 0;
  const i = Math.min(sorted.length - 1, Math.max(0, Math.ceil(p * sorted.length) - 1));
  return sorted[i];
}

async function main() {
  console.log(`LF backend load probe: users=${USERS} calls/user=${CALLS} rpc=${RPC} base=${BASE}`);
  const t0 = performance.now();
  const latencies = [];
  const authTimes = [];
  let usersConnected = 0;
  let callsOk = 0;
  let callsFailed = 0;

  const worker = async (index) => {
    try {
      const { token, authMs } = await authenticate();
      authTimes.push(authMs);
      const client = await RpcClient.connect(token);
      usersConnected += 1;
      try {
        for (let i = 0; i < CALLS; i++) {
          const r = await client.call(RPC, {});
          if (!r.transportError && r.payload && r.payload.ok !== false) {
            callsOk += 1;
            latencies.push(r.ms);
          } else {
            callsFailed += 1;
          }
        }
        // Nudge the event loop so sockets of all users actually interleave.
        await sleep(50);
      } finally {
        client.close();
      }
    } catch (e) {
      callsFailed += 1;
      console.error(`user ${index}: ${e.message}`);
    }
  };

  await Promise.all(Array.from({ length: USERS }, (_, i) => worker(i)));

  const elapsed = (performance.now() - t0) / 1000;
  latencies.sort((a, b) => a - b);
  authTimes.sort((a, b) => a - b);
  const sum = latencies.reduce((a, b) => a + b, 0);
  console.log(`\nSUMMARY users=${USERS} connected=${usersConnected} callsOk=${callsOk} callsFailed=${callsFailed} elapsed=${elapsed.toFixed(2)}s`);
  console.log(
    `RPC latency ms: mean=${latencies.length ? (sum / latencies.length).toFixed(2) : 'n/a'} min=${latencies[0]?.toFixed(2) ?? 'n/a'} ` +
      `p50=${percentile(latencies, 0.5).toFixed(2)} p95=${percentile(latencies, 0.95).toFixed(2)} p99=${percentile(latencies, 0.99).toFixed(2)} max=${latencies[latencies.length - 1]?.toFixed(2) ?? 'n/a'}`,
  );
  console.log(`auth latency ms: mean=${authTimes.length ? (authTimes.reduce((a, b) => a + b, 0) / authTimes.length).toFixed(1) : 'n/a'} p95=${percentile(authTimes, 0.95).toFixed(1)}`);
  console.log(`throughput: ${(callsOk / elapsed).toFixed(1)} RPC/s`);
  const ok = usersConnected === USERS && callsFailed === 0 && callsOk === USERS * CALLS;
  console.log(`VERDICT: ${ok ? 'PASS' : 'FAIL'}`);
  process.exit(ok ? 0 : 1);
}

main().catch((e) => {
  console.error('FATAL', e);
  process.exit(1);
});
