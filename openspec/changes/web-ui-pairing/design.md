## Context

The firmware side of client pairing is in place (`openspec/specs/client-pairing/spec.md`). The web UI in `web/src` makes about 30 `fetch` calls to the device in 15 files and opens one WebSocket (`ApiService.connect`). None of it links to an API address from an `<img>` or an `<a>`: profile images, shot files and the core dump are all fetched. The settings form has `action='/api/settings'` but submits through its `onSubmit` handler.

The page is served on two kinds of origin: `http://<address>` on the LAN, where the browser has no `crypto.subtle` and no secure-context storage, and `https://` behind a proxy.

## Decisions

**One choke point: `window.fetch` is replaced once.** `deviceAuth.js` wraps `window.fetch` at start. A request is signed when it goes to the page's own origin and its decoded path is protected (the same rule as `client_auth::isProtected`, checked against the shared vectors). Everything else passes through untouched. No call site is edited. Upstream already replaces `window.fetch` once for its app shell (`app/machines.js`), so this is a pattern the code base knows. Alternative considered: a `deviceFetch` function that every call site imports. That is 30 edited upstream lines to conflict at each rebase, and a new call site that forgets it fails only when the switch is on.

**The socket is opened through one function.** `ApiService.connect` calls `openDeviceSocket(url)` instead of `new WebSocket(url)`. It signs the URL when the browser is paired and the URL is the page's own `/ws`, and watches for a close that comes before an open, which is all a browser shows of a refused upgrade. Signing is synchronous, so `connect` gains no `await` and no window in which two sockets could be created. This needs `boot` to be known before the first connect, so `index.jsx` awaits `startDeviceAuth()` before it creates the `ApiService`.

**Pure-JS SHA-256 on every origin.** `sha256.js` is about 80 lines and is used everywhere, including on `https`. One code path means the path that is tested against the vectors is the one that runs. The cost is nothing that matters: one HMAC over about 60 bytes per request. Alternative considered: `crypto.subtle` when present. It is asynchronous, which would make socket signing asynchronous, and it would leave the fallback as the less exercised path.

**The key is in `localStorage`.** One entry, `gaggimate.client`, holding `{v, id, cid, name, key}` with the key as hex. It is read on each use, so a second tab sees a pairing or a forget at once. `localStorage` is readable by any script on the origin; the page loads no third-party script, and the same origin already keeps the Visualizer password there. A non-extractable `CryptoKey` in IndexedDB would keep the key from being copied out, but `crypto.subtle` is missing on `http://<address>`, which is the main way in. Simplest store that works on both origins; the exposure is stated in the spec.

**Three modules, by kind of work.** `sha256.js` (hash), `auth.js` (the scheme: base32, pairing strings, proof, key, token, path class, counter; no browser objects, so `node --test` runs it against `test/client_auth_vectors.json`), `deviceAuth.js` (the browser: storage, the fetch wrapper, the socket, pairing, and a signal with the state the dialog renders). `deviceAuth.js` takes `fetch`, storage, clock, random source and `location` as arguments so its rules are tested in Node with fakes.

**A paired browser always signs.** If `/api/auth` has not answered yet (the display was away when the page asked), the socket URL is still signed, with an empty per-boot value. The display refuses it, the close without an open makes the browser ask `/api/auth`, and the next attempt is signed properly. The alternative, opening the socket unsigned, would be accepted while the switch is off and would show up in the display's count of unsigned requests as if a client could not sign.

**States.** The signal holds one of: `open` (no key, nothing refused), `paired`, `unpaired` (a request without a token was answered 401), `refused` (a signed request was answered 401 twice; the reason is kept). The dialog shows for `unpaired` and `refused`, and when the owner opens it from Settings. Once refused, later requests are sent signed once, without the retry, so a dead key does not triple the traffic; a signed request that succeeds returns the state to `paired`.

**Reload after pairing or forgetting.** Requests that failed before pairing are not retried by their callers and the socket waits out its back-off. A reload restarts all of it signed. When the page is opened from the QR code, pairing happens before the first render, so no reload is needed there.

**The fragment is removed first.** `startDeviceAuth()` reads `location.hash`, and when it is a pairing fragment calls `history.replaceState` to drop it before any request and before the app renders. The code then lives only in a local variable until the pairing request returns. A `hashchange` listener handles a pairing address opened in a tab that already shows the web UI. What cannot be promised: a browser may have written the full address to its own history database when it navigated, before any script ran. The code is single-use and dead after 120 seconds, so what is left there is inert.

**Derived name.** `<Browser> on <Platform>` from the user agent (for example `Chrome on Mac`), ASCII, since the panel's fonts show only ASCII. The typed dialog lets the owner change it.

**English text, no Lingui macros, in the new components.** A Lingui message must be extracted into the eight `messages.po` files, which are upstream files that change with every upstream release. The dialog is for one owner. If this goes upstream it gets macros then.

**The app shell is left out.** `startDeviceAuth()` is not called when `isApp` is true, and `openDeviceSocket` is a plain `new WebSocket` until it has been started.

**Grind-by-Sync origin check.** `WebUIPlugin::isOriginAllowed` is private. Its body moves to `src/display/core/RequestOrigin.h` (a free function taking the request and the settings; it needs Arduino types, so it is not in `OriginPolicy.h`), `WebUIPlugin` calls it, and the Grind-by-Sync body handler adds it to its condition. This is a refactoring commit followed by a one-condition fix.

## Upstream files edited

- `web/src/index.jsx`: an import, `await startDeviceAuth()` in `boot()` and `<PairingPrompt />` beside `<App />`. `boot()` is the only place that runs before the first request and the first socket.
- `web/src/services/ApiService.js`: an import, and `openDeviceSocket(socketUrl)` in place of `new WebSocket(socketUrl)`. A browser cannot set a header on a WebSocket, so the URL must be signed where the socket is made.
- `web/src/pages/Settings/tabs/SystemTab.jsx`: an import and `<PairingCard />`. A card has to be placed by the page that shows it.
- `src/display/plugins/mahlkonig/MahlkonigPlugin.cpp`: one more condition beside `ClientAuth.authorize`, and an include. The body handler is the only code that sees the body before the middleware.
- `src/display/plugins/WebUIPlugin.cpp`: `isOriginAllowed` (fork code inside an upstream file) becomes a call to the shared function.

## Risks / Trade-offs

- A request made with `XMLHttpRequest`, `sendBeacon`, an `<img>` or a form post would bypass the wrapper. → None exists today (checked with grep); the browser test runs with pairing required, where any such request fails visibly, and the panel's unsigned count shows it while the switch is off.
- Two tabs share one key and each keeps its own last counter. Two requests in the same millisecond can collide; one is answered `replay`. → The retry sends it again with a new counter.
- A browser whose clock is set back after it has signed with a later time is refused with `replay` until the display restarts or the browser pairs again (design of `client-pairing`). → The dialog names the clock for that reason.
- `window.fetch` is a global patch. → It is installed once, only in the browser build, and passes through everything it does not sign, including `Request` objects.
- The retry sends a body twice. → Bodies in the web UI are strings, `FormData` and `Blob`s, which can be re-sent; a request whose body is a stream is sent once and not retried.
- The dialog's text is not translated.

## Migration

Ship as a fork release with the switch off. Pair each browser from Settings, System (or by scanning the QR code), watch "Unsigned requests since boot" on the panel stay at zero while the paired browsers are used, then turn the switch on at the screen. Rollback is the switch.
