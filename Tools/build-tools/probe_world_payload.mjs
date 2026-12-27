// Probe: find the realtime-socket payload ceiling for lf_save_world.
// Sends increasing structure counts and reports which ones get a verdict vs hang the socket.
const BASE = 'http://127.0.0.1:7350';
const HOST_KEY = process.env.NAKAMA_SERVER_KEY || 'defaultkey';
const WS_URL = BASE.replace(/^http/, 'ws') + '/ws';
const hex = (n = 8) => Array.from({ length: n }, () => '0123456789abcdef'[Math.floor(Math.random() * 16)]).join('');

async function token() {
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: { Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'), 'Content-Type': 'application/json' },
    body: JSON.stringify({ email: `probe-${hex(10)}@livingfrontier.local`, password: 'probe-password' }),
  });
  return (await res.json()).token;
}

function connect(t) {
  return new Promise((resolve, reject) => {
    const ws = new WebSocket(`${WS_URL}?token=${encodeURIComponent(t)}&format=json`);
    ws.onopen = () => resolve(ws);
    ws.onerror = () => reject(new Error('ws error'));
    setTimeout(() => reject(new Error('timeout')), 8000);
  });
}

function call(ws, id, payload) {
  const cid = 'c' + Math.floor(Math.random() * 1e9);
  return new Promise((resolve) => {
    const timer = setTimeout(() => resolve({ outcome: 'NO_VERDICT_TIMEOUT' }), 8000);
    ws.onmessage = (ev) => {
      let m;
      try { m = JSON.parse(ev.data); } catch { return; }
      if (m.cid !== cid) return;
      clearTimeout(timer);
      resolve({ outcome: 'verdict', body: m.error ? m.error : m.rpc?.payload });
    };
    ws.send(JSON.stringify({ cid, rpc: { id, payload: JSON.stringify(payload) } }));
  });
}

const counts = [1, 10, 25, 40, 60, 100, 200, 513];
for (const n of counts) {
  const t = await token();
  const ws = await connect(t);
  const payload = {
    idempotencyKey: 'p' + hex(10),
    seq: 900 + n,
    structures: Array.from({ length: n }, (_, i) => ({
      id: `struct_${i}`, ownerId: 'char_probe', founderName: 'P',
      position: { x: 1.0, y: 2.0, z: 3.0 }, yaw: 0.0,
    })),
  };
  const bytes = JSON.stringify(payload).length;
  const r = await call(ws, 'lf_save_world', payload);
  let verdict = r.outcome;
  if (r.body) {
    try { const b = typeof r.body === 'string' ? JSON.parse(r.body) : r.body; verdict = b.ok ? 'ok' : b.error; } catch { verdict = String(r.body).slice(0, 40); }
  }
  console.log(`n=${String(n).padStart(4)} bytes=${String(bytes).padStart(6)} -> ${verdict}`);
  try { ws.close(); } catch {}
}
process.exit(0);
