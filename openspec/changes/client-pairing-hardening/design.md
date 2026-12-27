## Context

`client-pairing` checks a token in a server middleware. A WebSocket passes that check once, at its upgrade; afterwards `WebSocketHandler` acts on every message with no identity. The library (ESPAsyncWebServer 3.12.0) hands the upgrade request to the connect event (`AsyncWebSocket.cpp:937`), and `AsyncWebSocketClient::close` only queues a close frame and waits for the peer (`AsyncWebSocket.cpp:431-458`).

## Decisions

**The plugin keeps a list of admitted sockets.** `WebSocketHandler` tells `ClientAuthPlugin` when a socket opens (with the upgrade request, whose attributes hold the verdict and the client's slot) and when it closes. An entry is the socket id and the slot it was signed with, or none. Turning the switch on removes the entries without a slot; a revoke removes that slot's entries; both then ask the library to close those sockets. In setup access-point mode nothing is checked, so nothing is closed.

**Messages are gated, not only sockets closed.** A close frame is a request to the peer. `WebSocketHandler` therefore asks the plugin before handling a message and drops it when the socket is not on the list. Enforcement is immediate and does not depend on the client's behaviour. Alternative considered: closing the TCP connection outright, which the library does not offer for one client.

**A socket that opens during the change is caught too.** The verdict is taken at the upgrade, the socket is listed at the connect event a moment later. The listing re-applies the rule under the lock, so a socket whose upgrade was judged just before the switch or a revoke is refused at connect.

**Store, then apply.** Pair, revoke and the switch build the new table, write it, and replace the table in memory only when the write succeeded. `handlePair` keeps a copy of the pairing window and puts it back when the write fails, so the code can be used again. `PairingControl::revokeClient` and `setRequirePairing` return whether they took effect; the panel shows a line for four seconds when they did not.

**One reason, same work.** `check()` computes the MAC for an empty slot with a key of zeros and answers `bad-mac`. `Window::redeem` computes the proof with a code of zeros when no window is open or the slot differs. Field format checks (which do not depend on any secret or on whether a window is open) still return early.

**Wiping.** `client_auth::wipe` overwrites through a volatile pointer; `Wiped<T>` does it at scope exit. Used for the key in `handlePair`, the new code in `openPairing`, and `PairingState` (its destructor wipes the code). The panel no longer remembers the URL it drew; it remembers a serial number of the pairing window. The QR code and the text on screen necessarily hold the code while it is shown.

**The per-boot value is drawn at `webui:server:register`.** That event fires when Wi-Fi has connected or the access point is up, before the server listens. ESP-IDF documents `esp_random` as returning true random numbers "if Wi-Fi or Bluetooth are enabled" (`esp_random.h`); at plugin `setup()` neither is guaranteed. The pairing code is drawn at a tap on "Pair", by which time the radio is on.

## Upstream files edited

- `src/display/plugins/WebSocketHandler.cpp`: three calls in the event handler (socket opened, socket closed, message allowed). The connect, disconnect and data events are delivered only there.
- `src/display/plugins/WebSocketHandler.h`: `closeClient(id, code, reason)`, because the `AsyncWebSocket` is private to it.
- `sim/web/ESPAsyncWebServer.h` and `.cpp`: the connect event carries the request, as in the library; `AsyncWebSocket::close(id, …)`.
- `sim/platform/Preferences.h`: `g_simNvsFail`, so a failed write can be tested.

## Risks / Trade-offs

- One lock and one map lookup per WebSocket message. → Messages are a few per second at most.
- A client that ignores the close frame keeps a slot of three until the library's cleanup evicts it. → It receives nothing and its messages are dropped.
- A browser on the web UI is disconnected when the switch is turned on and must reconnect signed. → Intended; phase 2 makes the web UI sign.
