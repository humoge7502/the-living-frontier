// THE LIVING FRONTIER - persistent chat archive contract test.
//
// The game server's chat relay mirrors accepted lines to the Nakama chat archive
// (lf_chat_append) and reloads the newest lines on start (lf_chat_load). Both RPCs are restricted
// to the world-server account (the relay authenticates as it, like the world document).
//
// This suite writes the chat archive (bounded FIFO, max 200 lines) and is therefore intended for a
// fresh/disposable stack (the CI backend-integration job runs it via --world). It does not touch
// the world document.
//
// Usage: node Tests/Integration/nakama_chat_smoke.mjs [base_url] [server_key]

const BASE = process.argv[2] || 'http://127.0.0.1:7350';
const HOST_KEY = process.argv[3] || process.env.NAKAMA_SERVER_KEY || 'defaultkey';
const WS_URL = BASE.replace(/^http/, 'ws') + '/ws';

const results = [];
function check(name, passed, detail = '') {
  results.push([name, passed]);
  console.log(`${passed ? 'PASS' : 'FAIL'}  ${name}${detail ? ' - ' + detail : ''}`);
}
const hex = (n = 10) => Array.from({ length: n }, () => '0123456789abcdef'[Math.floor(Math.random() * 16)]).join('');

async function authenticate(email, password) {
  const res = await fetch(`${BASE}/v2/account/authenticate/email?create=true`, {
    method: 'POST',
    headers: {
      Authorization: 'Basic ' + Buffer.from(HOST_KEY + ':').toString('base64'),
      'Content-Type': 'application/json',
    },
    body: JSON.stringify({ email, password }),
  });
  const body = await res.json();
  if (!body.token) throw new Error(`authentication failed: ${JSON.stringify(body)}`);
  return body.token;
}

class RpcClient {
  constructor(ws) { this.ws = ws; this.pending = new Map(); this.seq = 0; }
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
    try { msg = JSON.parse(ev.data); } catch { return; }
    if (msg.cid && this.pending.has(msg.cid)) {
      const { resolve, timer } = this.pending.get(msg.cid);
      clearTimeout(timer);
      this.pending.delete(msg.cid);
      if (msg.error) { resolve({ transportError: msg.error }); return; }
      let payload = msg.rpc?.payload ?? '{}';
      if (typeof payload === 'string') { try { payload = JSON.parse(payload); } catch { /* leave */ } }
      resolve(payload);
    }
  }
  call(id, payload) {
    const cid = `c${++this.seq}`;
    return new Promise((resolve) => {
      const timer = setTimeout(() => { this.pending.delete(cid); resolve({ transportError: 'timeout' }); }, 15000);
      this.pending.set(cid, { resolve, timer });
      this.ws.send(JSON.stringify({ cid, rpc: { id, payload: JSON.stringify(payload) } }));
    });
  }
  close() { try { this.ws.close(); } catch { /* ignore */ } }
}

function finish() {
  const failed = results.filter(([, ok]) => !ok).length;
  console.log(`\nSUMMARY: ${results.length - failed} passed, ${failed} failed`);
  process.exit(failed ? 1 : 0);
}

async function main() {
  let world;
  let player;
  try {
    world = await RpcClient.connect(await authenticate('world_main@livingfrontier.local', 'local-dev-password'));
    check('world-server account authenticates', true);
    player = await RpcClient.connect(await authenticate(`chat-${hex(10)}@livingfrontier.local`, 'chat-smoke-password'));
    check('a normal player account authenticates', true);
  } catch (e) {
    check('authenticate', false, e.message);
    return finish();
  }

  const baseline = await world.call('lf_chat_load', {});
  const baseSeq = typeof baseline?.seq === 'number' ? baseline.seq : -1;
  check('the archive load answers ok with a sequence and messages array',
    baseline?.ok === true && baseSeq >= 0 && Array.isArray(baseline?.messages),
    JSON.stringify({ seq: baseline?.seq, count: baseline?.messages?.length }));

  const marker = 'chat-smoke-' + hex(8);
  const app1 = await world.call('lf_chat_append', { speaker: 'SmokePilot', text: marker });
  check('appending a line returns the next sequence and an ok verdict',
    app1?.ok === true && app1?.seq === baseSeq + 1, JSON.stringify(app1));

  const after = await world.call('lf_chat_load', { limit: 5 });
  const last = (after?.messages || [])[(after?.messages || []).length - 1] || {};
  check('the appended line is returned by load (newest last) with seq/speaker/text/time',
    after?.ok === true && last.text === marker && last.speaker === 'SmokePilot' && last.seq === baseSeq + 1 &&
      typeof last.at === 'number',
    JSON.stringify(last));

  const one = await world.call('lf_chat_load', { limit: 1 });
  check('load limit=1 returns only the newest line',
    one?.ok === true && Array.isArray(one.messages) && one.messages.length === 1 && one.messages[0].text === marker,
    JSON.stringify(one?.messages));

  const badLimit0 = await world.call('lf_chat_load', { limit: 0 });
  const badLimitBig = await world.call('lf_chat_load', { limit: 201 });
  check('invalid load limits are refused (0 and 201)',
    badLimit0?.ok === false && badLimit0?.error === 'invalid_limit' &&
      badLimitBig?.ok === false && badLimitBig?.error === 'invalid_limit',
    `${JSON.stringify(badLimit0)} ${JSON.stringify(badLimitBig)}`);

  const emptyText = await world.call('lf_chat_append', { speaker: 'SmokePilot', text: '   ' });
  const longText = await world.call('lf_chat_append', { speaker: 'SmokePilot', text: 'x'.repeat(161) });
  const emptySpeaker = await world.call('lf_chat_append', { speaker: '', text: 'hello' });
  const longSpeaker = await world.call('lf_chat_append', { speaker: 's'.repeat(41), text: 'hello' });
  const control = await world.call('lf_chat_append', { speaker: 'SmokePilot', text: 'hello\u0007world\nnext' });
  check('empty/oversized text and empty/oversized speaker are refused',
    emptyText?.error === 'invalid_chat_text' && longText?.error === 'invalid_chat_text' &&
      emptySpeaker?.error === 'invalid_chat_speaker' && longSpeaker?.error === 'invalid_chat_speaker',
    `${JSON.stringify(emptyText)} ${JSON.stringify(longText)} ${JSON.stringify(emptySpeaker)} ${JSON.stringify(longSpeaker)}`);
  check('control characters in a chat line are refused', control?.error === 'invalid_chat_control', JSON.stringify(control));

  const unchanged = await world.call('lf_chat_load', { limit: 1 });
  check('the archive is unchanged after the refused appends',
    unchanged?.ok === true && unchanged.messages?.length === 1 && unchanged.messages[0].seq === baseSeq + 1,
    JSON.stringify(unchanged?.messages));

  const playerAppend = await player.call('lf_chat_append', { speaker: 'Player', text: 'should be refused' });
  const playerLoad = await player.call('lf_chat_load', {});
  check('a normal player account is refused append and load (forbidden)',
    playerAppend?.ok === false && playerAppend?.error === 'forbidden' &&
      playerLoad?.ok === false && playerLoad?.error === 'forbidden',
    `${JSON.stringify(playerAppend)} ${JSON.stringify(playerLoad)}`);

  // --- Moderation (lf_chat_delete): world-server only, removes one archived line by seq and
  // never reissues the deleted sequence number.
  const playerDelete = await player.call('lf_chat_delete', { seq: baseSeq + 1 });
  check('a normal player account is refused chat moderation (forbidden)',
    playerDelete?.ok === false && playerDelete?.error === 'forbidden', JSON.stringify(playerDelete));

  const badSeqZero = await world.call('lf_chat_delete', { seq: 0 });
  const badSeqNeg = await world.call('lf_chat_delete', { seq: -1 });
  const badSeqType = await world.call('lf_chat_delete', { seq: 'abc' });
  const badSeqMissing = await world.call('lf_chat_delete', {});
  check('invalid delete sequences are refused (0, negative, non-integer, missing)',
    badSeqZero?.error === 'invalid_chat_seq' && badSeqNeg?.error === 'invalid_chat_seq' &&
      badSeqType?.error === 'invalid_chat_seq' && badSeqMissing?.error === 'invalid_chat_seq',
    `${JSON.stringify(badSeqZero)} ${JSON.stringify(badSeqNeg)} ${JSON.stringify(badSeqType)} ${JSON.stringify(badSeqMissing)}`);

  const del1 = await world.call('lf_chat_delete', { seq: baseSeq + 1 });
  check('the world server can delete an archived line by its sequence number',
    del1?.ok === true && del1?.removed === true && del1?.count === 0 && del1?.seq === baseSeq + 1,
    JSON.stringify(del1));

  const afterDelete = await world.call('lf_chat_load', {});
  check('the deleted line is gone from the archive and the seq counter is preserved',
    afterDelete?.ok === true && afterDelete.messages?.length === 0 && afterDelete.seq === baseSeq + 1,
    JSON.stringify(afterDelete));

  const marker2 = 'chat-smoke-after-delete-' + hex(6);
  const app2 = await world.call('lf_chat_append', { speaker: 'SmokePilot', text: marker2 });
  check('a later append continues the sequence and the deleted seq is not reissued',
    app2?.ok === true && app2?.seq === baseSeq + 2, JSON.stringify(app2));

  const delGone = await world.call('lf_chat_delete', { seq: baseSeq + 1 });
  check('deleting an already-deleted / unknown sequence answers ok with removed false',
    delGone?.ok === true && delGone?.removed === false && delGone?.count === 1 && delGone?.seq === baseSeq + 2,
    JSON.stringify(delGone));

  const latest = await world.call('lf_chat_load', { limit: 1 });
  check('the post-delete archive holds only the new line',
    latest?.ok === true && latest.messages?.length === 1 && latest.messages[0].text === marker2 &&
      latest.messages[0].seq === baseSeq + 2,
    JSON.stringify(latest?.messages));

  const unauth = await fetch(`${BASE}/v2/rpc/lf_chat_load`, { method: 'POST', body: '{}' });
  check('HTTP RPC without authentication returns 401', unauth.status === 401, `status ${unauth.status}`);

  world.close();
  player.close();
  finish();
}

main().catch((e) => {
  check('unexpected exception', false, e?.stack || String(e));
  finish();
});
