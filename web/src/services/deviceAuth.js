// Client pairing in the browser: keeps this browser's key, signs the web UI's requests to the display and its
// WebSocket, pairs, and tells the pairing dialog what the display said. The scheme itself is auth.js.
//
// The web UI calls fetch() in some 30 places. Instead of editing them, startDeviceAuth() replaces window.fetch
// once, and ApiService opens its socket through openDeviceSocket(). A browser with no key sends exactly what it
// sent before.
import { signal } from '@preact/signals';
import {
  TOKEN_HEADER,
  TOKEN_PARAMETER,
  deriveKey,
  deriveName,
  fromHex,
  isProtected,
  nextCounter,
  pairingProof,
  parsePairingString,
  requestToken,
  signedPath,
  toHex,
  validName,
} from './auth.js';

// One record per origin: { v, id, cid, name, key }. localStorage is readable by any script on this origin; the
// browser has no stronger store on http://<address>. See "Who can read the browser's key" in the spec.
export const STORAGE_KEY = 'gaggimate.client';
const RECORD_VERSION = 1;
const FRAGMENT_PREFIX = '#gm1.';
const REFUSALS = ['unpaired', 'malformed', 'bad-mac', 'replay'];
const DISCOVERY_TIMEOUT_MS = 5000;
const PAIRING_TIMEOUT_MS = 10000;

// status: 'open' (no key, nothing refused), 'paired', 'unpaired' (the display wants a token and there is no key),
// 'refused' (the display no longer accepts the key; `reason` is its word for why).
// client: { cid, name } of the stored key, or null. dialog: the owner asked for the pairing dialog.
// pairError: the failed result of the last pairing from an address ({ error, cid? }), for the dialog to show.
export const initialState = () => ({
  status: 'open',
  reason: null,
  client: null,
  dialog: false,
  pairError: null,
});
export const authState = signal(initialState());

export function createDeviceAuth({
  fetch: baseFetch,
  storage,
  location,
  history,
  WebSocket,
  reload,
  now = Date.now,
  randomBytes = length => crypto.getRandomValues(new Uint8Array(length)),
  userAgent = '',
  state = authState,
}) {
  let device = null; // { id, boot, required } as /api/auth last reported it
  let discovery = null; // the request for it that is under way
  let lastCounter = 0;

  const update = changes => {
    const current = state.value;
    if (Object.entries(changes).some(([key, value]) => current[key] !== value)) {
      state.value = { ...current, ...changes };
    }
  };

  function storedClient() {
    try {
      const record = JSON.parse(storage.getItem(STORAGE_KEY));
      const sound =
        record?.v === RECORD_VERSION &&
        typeof record.id === 'string' &&
        Number.isInteger(record.cid) &&
        typeof record.name === 'string' &&
        /^[0-9a-f]{64}$/.test(record.key);
      return sound ? record : null;
    } catch {
      return null;
    }
  }

  // The key to sign with: the stored one, unless the display is known to be another one. A paired browser
  // signs even before it has heard from the display; the refusal that follows makes it ask.
  function signingClient() {
    const client = storedClient();
    return client && (!device || client.id === device.id) ? client : null;
  }

  async function timed(ms, request) {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), ms);
    try {
      return await request(controller.signal);
    } finally {
      clearTimeout(timer);
    }
  }

  // Asks the display who it is and for its per-boot value. Requests that find out together share one answer.
  // Resolves to null when the display does not answer; what it said last time is kept.
  function discover() {
    discovery ??= timed(DISCOVERY_TIMEOUT_MS, async signal => {
      const response = await baseFetch('/api/auth', { cache: 'no-store', signal });
      if (!response.ok) throw new Error(`GET /api/auth ${response.status}`);
      const { id, boot, required } = await response.json();
      device = { id, boot, required: Boolean(required) };
      return device;
    })
      .catch(() => null)
      .then(answer => {
        discovery = null;
        showClient();
        return answer;
      });
    return discovery;
  }

  function showClient() {
    const client = signingClient();
    update({ client: client && { cid: client.cid, name: client.name } });
  }

  function token(client, method, path) {
    lastCounter = nextCounter(now(), lastCounter);
    return requestToken({
      key: fromHex(client.key),
      boot: device?.boot ?? '',
      cid: client.cid,
      ctr: lastCounter,
      method,
      path,
    });
  }

  const accepted = () => update({ status: 'paired', reason: null });

  async function refusal(response) {
    const text = (await response.clone().text()).trim();
    return REFUSALS.includes(text) ? text : 'refused';
  }

  async function unsigned(input, init) {
    const response = await baseFetch(input, init);
    if (response.status === 401) update({ status: 'unpaired', reason: 'unpaired' });
    // The owner may have turned the requirement off again while the dialog was up.
    else if (state.value.status === 'unpaired') update({ status: 'open', reason: null });
    return response;
  }

  async function signedFetch(input, init) {
    const isRequest = typeof Request !== 'undefined' && input instanceof Request;
    const url = new URL(isRequest ? input.url : String(input), location.href);
    const path = signedPath(url.pathname);
    if (url.origin !== location.origin || !isProtected(path)) return baseFetch(input, init);
    if (!storedClient()) return unsigned(input, init);
    if (!device) await discover();
    if (!signingClient()) return unsigned(input, init);

    const method = (init?.method ?? (isRequest ? input.method : 'GET')).toUpperCase();
    const send = client => {
      const headers = new Headers(init?.headers ?? (isRequest ? input.headers : undefined));
      headers.set(TOKEN_HEADER, token(client, method, path));
      return baseFetch(isRequest ? input.clone() : input, { ...init, headers });
    };

    let response = await send(signingClient());
    if (response.status !== 401) {
      accepted();
      return response;
    }
    // A stream can be read once, and a key the display has already refused twice is not worth three requests.
    const once = typeof ReadableStream !== 'undefined' && init?.body instanceof ReadableStream;
    if (once || state.value.status === 'refused') return response;

    // The display may have restarted: its per-boot value is part of every signature. Ask again, try once more.
    await discover();
    const client = signingClient();
    if (!client) return response;
    response = await send(client);
    if (response.status === 401) update({ status: 'refused', reason: await refusal(response) });
    else accepted();
    return response;
  }

  // A browser shows nothing of a refused WebSocket upgrade but a close without an open. Find out why here, so
  // the next attempt signs with the current per-boot value and the dialog can say what is wrong.
  async function socketDidNotOpen() {
    const info = await discover();
    if (!info) return; // the display is not reachable; that is not about pairing
    if (signingClient()) await signedFetch('/api/status', { cache: 'no-store' }).catch(() => {});
    else if (info.required) update({ status: 'unpaired', reason: 'unpaired' });
  }

  function openSocket(url) {
    const target = new URL(url, location.href);
    const own = target.host === location.host && target.pathname === '/ws';
    const client = own ? signingClient() : null;
    if (client) target.searchParams.set(TOKEN_PARAMETER, token(client, 'GET', '/ws'));
    const socket = new WebSocket(client ? target.href : url);
    if (own) {
      let opened = false;
      socket.addEventListener('open', () => {
        opened = true;
      });
      socket.addEventListener('close', () => {
        if (!opened) socketDidNotOpen();
      });
    }
    return socket;
  }

  // Pairs with what the panel shows. Resolves to { ok: true } or { ok: false, error } with error one of
  // 'incomplete', 'name', 'unreachable', 'rejected', 'failed', 'storage'. A key already held is kept on failure.
  async function pair(text, name = deriveName(userAgent)) {
    const parsed = parsePairingString(text);
    if (!parsed) return { ok: false, error: 'incomplete' };
    if (!validName(name)) return { ok: false, error: 'name' };
    const { cid, code } = parsed;
    try {
      const info = await discover();
      if (!info) return { ok: false, error: 'unreachable' };
      const cn = toHex(randomBytes(16));
      const body = new URLSearchParams({ cid, cn, name, proof: pairingProof(code, cid, cn, name) });
      let response;
      try {
        response = await timed(PAIRING_TIMEOUT_MS, signal =>
          baseFetch('/api/pair', { method: 'POST', body, signal }),
        );
      } catch {
        return { ok: false, error: 'unreachable' };
      }
      if (response.status !== 200) {
        return { ok: false, error: response.status === 403 ? 'rejected' : 'failed' };
      }
      const record = {
        v: RECORD_VERSION,
        id: info.id,
        cid,
        name,
        key: toHex(deriveKey(code, cid, cn)),
      };
      try {
        storage.setItem(STORAGE_KEY, JSON.stringify(record));
      } catch {
        return { ok: false, error: 'storage', cid };
      }
      update({ status: 'paired', reason: null, client: { cid, name }, pairError: null });
      return { ok: true };
    } finally {
      code.fill(0);
    }
  }

  // Takes a pairing fragment out of the address bar and out of this history entry, and returns it.
  function takeFragment() {
    const fragment = location.hash;
    if (!fragment.startsWith(FRAGMENT_PREFIX)) return null;
    history.replaceState(history.state, '', location.pathname + location.search);
    return fragment;
  }

  // Before the first request: removes a pairing fragment, learns the display's per-boot value when there is a
  // key to sign with, and pairs when the page was opened from the QR code.
  async function start() {
    const fragment = takeFragment();
    if (storedClient()) {
      await discover();
      if (signingClient()) update({ status: 'paired' });
      showClient();
    }
    if (fragment) {
      const result = await pair(fragment);
      if (!result.ok) update({ dialog: true, pairError: result });
    }
  }

  return {
    fetch: signedFetch,
    openSocket,
    start,
    // A pairing address opened in a tab that already shows the web UI.
    async fragmentChanged() {
      const fragment = takeFragment();
      if (!fragment) return;
      const result = await pair(fragment);
      if (result.ok) reload();
      else update({ dialog: true, pairError: result });
    },
    // From the dialog. The page reloads so that every request and the socket start again, signed.
    async pairAndReload(text, name) {
      const result = await pair(text, name);
      if (result.ok) reload();
      return result;
    },
    forget() {
      storage.removeItem(STORAGE_KEY);
      reload();
    },
    showDialog: () => update({ dialog: true, pairError: null }),
    hideDialog: () => update({ dialog: false, pairError: null }),
  };
}

// Some privacy settings make the localStorage property itself throw. Such a browser cannot keep a key.
function browserStorage() {
  try {
    return window.localStorage;
  } catch {
    return {
      getItem: () => null,
      removeItem: () => {},
      setItem: () => {
        throw new Error('no storage');
      },
    };
  }
}

let active = null;

// Called once, before the first request and the first socket. Not used by the native app shell, which talks to
// another host and does not pair.
export async function startDeviceAuth() {
  active = createDeviceAuth({
    fetch: window.fetch.bind(window),
    storage: browserStorage(),
    location: window.location,
    history: window.history,
    WebSocket: window.WebSocket,
    reload: () => window.location.reload(),
    userAgent: window.navigator.userAgent,
  });
  window.fetch = active.fetch;
  window.addEventListener('hashchange', () => active.fragmentChanged());
  await active.start();
}

export const openDeviceSocket = url => (active ? active.openSocket(url) : new WebSocket(url));
export const defaultClientName = () => deriveName(globalThis.navigator?.userAgent);
export const pairBrowser = (text, name) => active.pairAndReload(text, name);
export const forgetBrowser = () => active.forget();
export const showPairingDialog = () => active.showDialog();
export const hidePairingDialog = () => active.hideDialog();
