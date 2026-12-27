import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';
import { signal } from '@preact/signals';
import {
  deriveKey,
  fromHex,
  isProtected,
  pairingProof,
  requestToken,
  signedPath,
  toHex,
} from '../src/services/auth.js';
import { STORAGE_KEY, createDeviceAuth, initialState } from '../src/services/deviceAuth.js';

const vectors = JSON.parse(
  readFileSync(new URL('../../test/client_auth_vectors.json', import.meta.url), 'utf8'),
);
const example = vectors.cases[0];

const ORIGIN = 'http://192.168.1.50';
const ID = 'aabbccddeeff';
const KEY = 'ab'.repeat(32);

// A display as far as the web UI can tell: /api/auth, /api/pair and the token check on protected paths.
// It checks tokens with requestToken, which auth.test.js holds to the shared vectors.
class FakeDisplay {
  id = ID;
  boot = '0123456789abcdef';
  required = false;
  clients = {}; // cid -> key hex
  seen = new Set();
  pairing = null; // { cid, code }
  log = []; // { method, path, query, token, body }
  unsigned = 0;

  fetch = async (input, init = {}) => {
    const request = new Request(new URL(input instanceof Request ? input.url : input, ORIGIN), {
      ...(input instanceof Request ? { method: input.method, headers: input.headers } : {}),
      ...init,
      signal: undefined,
    });
    const url = new URL(request.url);
    if (url.origin !== ORIGIN) {
      this.log.push({ origin: url.origin, token: request.headers.get('X-GM-Auth') });
      return new Response('elsewhere');
    }
    const path = signedPath(url.pathname);
    const token = request.headers.get('X-GM-Auth');
    const body = init.body ? await request.text() : '';
    this.log.push({ method: request.method, path, query: url.search, token, body });
    if (path === '/api/auth') {
      const { id, boot, required } = this;
      return Response.json({ id, api: 1, auth: 1, required, boot });
    }
    if (path === '/api/pair') return this.pair(new URLSearchParams(body));
    if (!isProtected(path)) return new Response('page');
    const refused = this.check(token, request.method, path);
    return refused ? new Response(refused, { status: 401 }) : new Response('{"ok":true}');
  };

  check(token, method, path) {
    if (!token) {
      if (this.required) return 'unpaired';
      this.unsigned++;
      return null;
    }
    const [, cid, ctr] = token.split('.');
    const key = fromHex(this.clients[cid] ?? '00'.repeat(32));
    if (token !== requestToken({ key, boot: this.boot, cid, ctr, method, path })) return 'bad-mac';
    if (this.seen.has(token)) return 'replay';
    this.seen.add(token);
    return null;
  }

  pair(form) {
    const { cid, cn, name, proof } = Object.fromEntries(form);
    const open = this.pairing;
    if (!open || String(open.cid) !== cid || pairingProof(open.code, cid, cn, name) !== proof) {
      return new Response('', { status: 403 });
    }
    this.clients[cid] = toHex(deriveKey(open.code, cid, cn));
    this.pairing = null;
    return Response.json({ cid: Number(cid) });
  }

  requests(path) {
    return this.log.filter(entry => entry.path === path);
  }
}

class FakeSocket {
  static made = [];
  listeners = {};
  constructor(url) {
    this.url = url;
    FakeSocket.made.push(this);
  }
  addEventListener(type, listener) {
    (this.listeners[type] ??= []).push(listener);
  }
  fire(type) {
    for (const listener of this.listeners[type] ?? []) listener({});
  }
}

function browser({ paired = false, hash = '', clock = () => 1_800_000_000_000 } = {}) {
  const display = new FakeDisplay();
  const items = new Map();
  const storage = {
    getItem: key => items.get(key) ?? null,
    setItem: (key, value) => items.set(key, value),
    removeItem: key => items.delete(key),
  };
  if (paired) {
    display.clients[3] = KEY;
    storage.setItem(STORAGE_KEY, JSON.stringify({ v: 1, id: ID, cid: 3, name: 'test', key: KEY }));
  }
  const location = { href: `${ORIGIN}/${hash}`, origin: ORIGIN, host: '192.168.1.50', hash };
  location.pathname = '/';
  location.search = '';
  const replaced = [];
  const history = {
    state: null,
    replaceState(state, title, url) {
      replaced.push({ url, requestsBefore: display.log.length });
      location.hash = '';
    },
  };
  let reloads = 0;
  const state = signal(initialState());
  FakeSocket.made = [];
  const auth = createDeviceAuth({
    fetch: display.fetch,
    storage,
    location,
    history,
    WebSocket: FakeSocket,
    reload: () => reloads++,
    now: clock,
    randomBytes: () => fromHex(example.cn_hex),
    userAgent: 'Mozilla/5.0 (Macintosh) Chrome/140.0 Safari/537.36',
    state,
  });
  return { auth, display, storage, location, state, replaced, reloads: () => reloads };
}

const settle = () => new Promise(resolve => setImmediate(resolve));

test('a browser with no key sends what it sent before', async () => {
  const { auth, display, state } = browser();
  await auth.start();
  const init = { method: 'POST', body: 'a=1' };
  assert.equal((await auth.fetch('/api/settings', init)).status, 200);
  await auth.fetch('/api/history/index.bin');
  const socket = auth.openSocket('ws://192.168.1.50/ws');
  socket.fire('open');
  assert.equal(socket.url, 'ws://192.168.1.50/ws');
  assert.deepEqual(
    display.log.map(({ method, path, token, body }) => ({ method, path, token, body })),
    [
      { method: 'POST', path: '/api/settings', token: null, body: 'a=1' },
      { method: 'GET', path: '/api/history/index.bin', token: null, body: '' },
    ],
  );
  assert.equal(state.value.status, 'open');
});

test('a browser with no key is told when the display requires pairing', async () => {
  const { auth, display, state } = browser();
  display.required = true;
  await auth.start();
  assert.equal((await auth.fetch('/api/settings')).status, 401);
  assert.equal(state.value.status, 'unpaired');
  // The owner turns the requirement off again: the next request that is answered clears it.
  display.required = false;
  assert.equal((await auth.fetch('/api/settings')).status, 200);
  assert.equal(state.value.status, 'open');
});

test('a paired browser signs protected requests on its own origin and nothing else', async () => {
  const { auth, display, state } = browser({ paired: true });
  display.required = true;
  await auth.start();
  assert.equal(state.value.status, 'paired');
  assert.deepEqual(state.value.client, { cid: 3, name: 'test' });

  const responses = await Promise.all([
    auth.fetch('/api/settings'),
    auth.fetch('/api/history/recent.bin?limit=4', { cache: 'no-store' }),
    auth.fetch('/api/settings', { method: 'post', body: 'a=1', headers: { 'X-Test': 'kept' } }),
    auth.fetch(new Request(`${ORIGIN}/api/profiles/image?id=x`, { method: 'DELETE' })),
    auth.fetch('/api/history/a+b.slog'),
  ]);
  assert.deepEqual(
    responses.map(response => response.status),
    [200, 200, 200, 200, 200],
  );
  assert.equal(display.unsigned, 0);
  assert.equal(display.requests('/api/history/a b.slog').length, 1);
  assert.equal(display.requests('/api/auth').length, 1);

  await auth.fetch('/index.html');
  await auth.fetch('/api/auth');
  await auth.fetch('https://api.github.com/repos/x/y/releases');
  assert.equal(display.requests('/index.html')[0].token, null);
  assert.equal(display.requests('/api/auth')[1].token, null);
  assert.deepEqual(display.log.at(-1), { origin: 'https://api.github.com', token: null });
});

test('the caller’s headers and body reach the display with the token', async () => {
  const { display } = browser({ paired: true });
  const seen = [];
  const inner = display.fetch;
  const wrapped = createDeviceAuthWith(display, (input, init) => {
    seen.push(Object.fromEntries(new Headers(init.headers)));
    return inner(input, init);
  });
  await wrapped.start();
  await wrapped.fetch('/api/settings', {
    method: 'POST',
    body: 'a=1',
    headers: { 'X-Test': 'kept' },
  });
  assert.equal(seen.at(-1)['x-test'], 'kept');
  assert.match(seen.at(-1)['x-gm-auth'], /^v1\.3\.\d+\.[0-9a-f]{64}$/);
  assert.equal(display.requests('/api/settings')[0].body, 'a=1');
});

// A second browser on the same fake display, with its own fetch in front of the display's.
function createDeviceAuthWith(display, fetch) {
  const items = new Map([
    [STORAGE_KEY, JSON.stringify({ v: 1, id: ID, cid: 3, name: 'test', key: KEY })],
  ]);
  return createDeviceAuth({
    fetch,
    storage: { getItem: key => items.get(key) ?? null },
    location: { href: `${ORIGIN}/`, origin: ORIGIN, host: '192.168.1.50', hash: '' },
    history: {},
    WebSocket: FakeSocket,
    reload: () => {},
    state: signal(initialState()),
  });
}

test('counters rise even when the clock stands still', async () => {
  const { auth, display } = browser({ paired: true });
  await auth.start();
  for (let i = 0; i < 5; i++) await auth.fetch('/api/status');
  const counters = display.requests('/api/status').map(entry => Number(entry.token.split('.')[2]));
  assert.deepEqual(
    counters,
    [0, 1, 2, 3, 4].map(n => 1_800_000_000_000 + n),
  );
});

test('after the display restarts, a request succeeds with one extra request for /api/auth', async () => {
  const { auth, display, state } = browser({ paired: true });
  display.required = true;
  await auth.start();
  display.boot = 'fedcba9876543210';
  const response = await auth.fetch('/api/settings', { method: 'POST', body: 'a=1' });
  assert.equal(response.status, 200);
  assert.equal(display.requests('/api/auth').length, 2);
  // The body was sent again with the second attempt.
  assert.deepEqual(
    display.requests('/api/settings').map(entry => entry.body),
    ['a=1', 'a=1'],
  );
  assert.equal(state.value.status, 'paired');
});

test('a revoked browser is refused twice, told so, and then stops retrying', async () => {
  const { auth, display, state } = browser({ paired: true });
  await auth.start();
  delete display.clients[3];
  assert.equal((await auth.fetch('/api/settings')).status, 401);
  assert.equal(display.requests('/api/settings').length, 2);
  assert.deepEqual([state.value.status, state.value.reason], ['refused', 'bad-mac']);

  await auth.fetch('/api/settings');
  assert.equal(display.requests('/api/settings').length, 3);

  // Should the display accept the key again, the state follows.
  display.clients[3] = KEY;
  assert.equal((await auth.fetch('/api/settings')).status, 200);
  assert.equal(state.value.status, 'paired');
});

test('a 401 that still carries a body can be read by the caller', async () => {
  const { auth, display } = browser({ paired: true });
  await auth.start();
  delete display.clients[3];
  assert.equal(await (await auth.fetch('/api/settings')).text(), 'bad-mac');
});

test('a key for another display is not used', async () => {
  const { auth, display, state } = browser({ paired: true });
  display.id = '112233445566';
  display.required = true;
  await auth.start();
  assert.equal(state.value.client, null);
  assert.equal((await auth.fetch('/api/settings')).status, 401);
  assert.equal(display.requests('/api/settings')[0].token, null);
  assert.equal(state.value.status, 'unpaired');
  assert.equal(auth.openSocket('ws://192.168.1.50/ws').url, 'ws://192.168.1.50/ws');
});

test('the WebSocket of a paired browser is signed for GET /ws', async () => {
  const { auth, display } = browser({ paired: true });
  await auth.start();
  const socket = auth.openSocket('ws://192.168.1.50/ws');
  const token = new URL(socket.url).searchParams.get('gm');
  assert.equal(new URL(socket.url).pathname, '/ws');
  assert.equal(display.check(token, 'GET', '/ws'), null);
  // A socket to another host (the app shell watching another machine) is left alone.
  assert.equal(auth.openSocket('ws://192.168.1.77/ws').url, 'ws://192.168.1.77/ws');
});

test('a WebSocket that closes without opening makes the browser ask the display again', async () => {
  const { auth, display, state } = browser({ paired: true });
  display.required = true;
  await auth.start();
  display.boot = 'fedcba9876543210';
  const first = auth.openSocket('ws://192.168.1.50/ws');
  assert.equal(display.check(new URL(first.url).searchParams.get('gm'), 'GET', '/ws'), 'bad-mac');
  first.fire('close');
  await settle();
  const second = auth.openSocket('ws://192.168.1.50/ws');
  assert.equal(display.check(new URL(second.url).searchParams.get('gm'), 'GET', '/ws'), null);
  assert.equal(state.value.status, 'paired');

  // A socket that did open and closes later is the ordinary reconnect, not a refusal.
  const before = display.requests('/api/auth').length;
  second.fire('open');
  second.fire('close');
  await settle();
  assert.equal(display.requests('/api/auth').length, before);
});

test('a paired browser signs its socket even when the display did not answer at start', async () => {
  const { display } = browser({ paired: true });
  const answer = display.fetch;
  display.fetch = async () => {
    throw new TypeError('network');
  };
  const late = createDeviceAuthWith(display, (...args) => display.fetch(...args));
  await late.start();
  // Signed with no per-boot value: the display refuses it, which is what makes the browser ask.
  const first = late.openSocket('ws://192.168.1.50/ws');
  assert.equal(display.check(new URL(first.url).searchParams.get('gm'), 'GET', '/ws'), 'bad-mac');
  display.fetch = answer;
  first.fire('close');
  await settle();
  await settle();
  const second = late.openSocket('ws://192.168.1.50/ws');
  assert.equal(display.check(new URL(second.url).searchParams.get('gm'), 'GET', '/ws'), null);
  assert.equal(display.unsigned, 0);
});

test('a refused WebSocket tells a browser with no key that pairing is required', async () => {
  const { auth, display, state } = browser();
  display.required = true;
  await auth.start();
  auth.openSocket('ws://192.168.1.50/ws').fire('close');
  await settle();
  assert.equal(state.value.status, 'unpaired');
});

test('a refused WebSocket tells a revoked browser that its key is not accepted', async () => {
  const { auth, display, state } = browser({ paired: true });
  await auth.start();
  delete display.clients[3];
  auth.openSocket('ws://192.168.1.50/ws').fire('close');
  await settle();
  await settle();
  assert.equal(state.value.status, 'refused');
});

test('opened from the QR code: the fragment goes first, then the browser pairs', async () => {
  const { auth, display, storage, location, state, replaced, reloads } = browser({
    hash: `#gm1.${example.cid}.${example.code}`,
  });
  display.required = true;
  display.pairing = { cid: example.cid, code: fromHex(example.code_hex) };
  await auth.start();

  assert.deepEqual(replaced, [{ url: '/', requestsBefore: 0 }]);
  assert.equal(location.hash, '');
  const posted = new URLSearchParams(display.requests('/api/pair')[0].body);
  assert.equal(posted.get('name'), 'Chrome on Mac');
  assert.equal(posted.get('cn'), example.cn_hex);
  const record = JSON.parse(storage.getItem(STORAGE_KEY));
  // The same key the vectors give for this code, slot and client nonce.
  assert.deepEqual(record, {
    v: 1,
    id: ID,
    cid: example.cid,
    name: 'Chrome on Mac',
    key: example.key_hex,
  });
  assert.equal(JSON.stringify(record).includes(example.code), false);
  assert.equal(state.value.status, 'paired');
  assert.equal(state.value.dialog, false);
  assert.equal(reloads(), 0);
  assert.equal((await auth.fetch('/api/settings')).status, 200);
});

test('opened from a QR code that no longer works: the fragment still goes and the old key stays', async () => {
  const { auth, display, storage, state, replaced } = browser({
    paired: true,
    hash: `#gm1.${example.cid}.${example.code}`,
  });
  await auth.start();
  assert.equal(replaced.length, 1);
  assert.equal(JSON.parse(storage.getItem(STORAGE_KEY)).key, KEY);
  assert.deepEqual([state.value.dialog, state.value.pairError?.error], [true, 'rejected']);
  assert.equal((await auth.fetch('/api/settings')).status, 200);
  assert.equal(display.unsigned, 0);
});

test('another fragment is left alone', async () => {
  const { auth, replaced, display } = browser({ hash: '#section' });
  await auth.start();
  await auth.fragmentChanged();
  assert.equal(replaced.length, 0);
  assert.equal(display.log.length, 0);
});

test('pairing by typing: a malformed code or name sends nothing', async () => {
  const { auth, display, reloads } = browser();
  await auth.start();
  assert.deepEqual(await auth.pairAndReload('3-AAAQE-AYEAU', 'x'), {
    ok: false,
    error: 'incomplete',
  });
  assert.deepEqual(await auth.pairAndReload(example.typed, ''), { ok: false, error: 'name' });
  assert.deepEqual(await auth.pairAndReload(example.typed, 'x'.repeat(25)), {
    ok: false,
    error: 'name',
  });
  assert.equal(display.log.length, 0);
  assert.equal(reloads(), 0);
});

test('pairing by typing: a wrong code is rejected, the right one pairs and reloads', async () => {
  const { auth, display, storage, reloads } = browser();
  display.pairing = { cid: example.cid, code: fromHex(example.code_hex) };
  const wrong = vectors.cases[1].typed.replace(/^\d/, String(example.cid));
  assert.deepEqual(await auth.pairAndReload(wrong, 'desk'), { ok: false, error: 'rejected' });
  assert.equal(storage.getItem(STORAGE_KEY), null);
  assert.equal(reloads(), 0);

  assert.deepEqual(await auth.pairAndReload(example.typed.toLowerCase(), 'desk'), { ok: true });
  assert.equal(JSON.parse(storage.getItem(STORAGE_KEY)).name, 'desk');
  assert.equal(reloads(), 1);
});

test('pairing reports a display that cannot be reached or cannot save', async () => {
  const { display } = browser();
  const answer = display.fetch;
  display.fetch = async () => {
    throw new TypeError('network');
  };
  const offline = createDeviceAuth({
    fetch: (...args) => display.fetch(...args),
    storage: { getItem: () => null },
    location: { href: `${ORIGIN}/`, origin: ORIGIN, host: '192.168.1.50', hash: '' },
    history: {},
    WebSocket: FakeSocket,
    reload: () => {},
    randomBytes: () => fromHex(example.cn_hex),
    state: signal(initialState()),
  });
  assert.deepEqual(await offline.pairAndReload(example.typed, 'desk'), {
    ok: false,
    error: 'unreachable',
  });
  display.fetch = async (input, init) =>
    String(input) === '/api/pair' ? new Response('', { status: 500 }) : answer(input, init);
  assert.deepEqual(await offline.pairAndReload(example.typed, 'desk'), {
    ok: false,
    error: 'failed',
  });
});

test('forgetting removes the key and reloads', async () => {
  const { auth, storage, reloads } = browser({ paired: true });
  await auth.start();
  auth.forget();
  assert.equal(storage.getItem(STORAGE_KEY), null);
  assert.equal(reloads(), 1);
});
