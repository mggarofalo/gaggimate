# client-pairing Specification

## Purpose

Defines how a client of the display's web server is told apart from anything else on the network: it is paired once at the touch screen with a one-time code, holds a key of its own, and signs every `/api/` request and the WebSocket upgrade. Whether a signature is required is a switch at the touch screen that is off by default, so the capability changes nothing until the owner pairs the clients and turns it on. It is a fork addition; upstream's web server has no notion of who is asking.

The rules are in `src/display/core/ClientAuth.h`, `PairingCode.h` and `ClientTable.h`, applied by `src/display/plugins/ClientAuthPlugin`; the touch-screen panel is `src/display/ui/default/PairingOverlay`. Known answers for every implementation of the scheme are in `test/client_auth_vectors.json`. The display serves plain HTTP: this keeps clients without a key out, and does not hide or protect traffic from someone who can read or alter it on the network.

## Requirements

### Requirement: Pairing is opened only at the touch screen
The display SHALL open a pairing window only from the pairing panel on its touch screen. Opening a window SHALL reserve the lowest free client slot (1 to 8), draw a random 16-byte code and keep both in memory for 120 seconds. At most one window SHALL be open; opening another replaces it. When all 8 slots are used, the panel SHALL NOT offer to pair. No HTTP or WebSocket request SHALL be able to open a window, read the code, or learn whether a window is open.

#### Scenario: Owner starts pairing
- **WHEN** the owner taps "Pair" with slots 1 and 2 in use
- **THEN** the panel shows a code for slot 3 and a countdown from 120 seconds

#### Scenario: Window runs out
- **WHEN** 120 seconds pass without a successful pairing
- **THEN** the code no longer pairs anything and the panel returns to the client list

#### Scenario: All slots in use
- **WHEN** 8 clients are paired
- **THEN** "Pair" is disabled until one is revoked

### Requirement: The code is shown as a QR code and as typeable text
While a window is open the panel SHALL show the code two ways: a QR code holding `http://<device address>/#gm1.<slot>.<CODE>`, and the text `<slot>-<CODE>` with `CODE` in groups of five. `CODE` SHALL be the 16 bytes in RFC 4648 base32, upper case, without padding (26 characters).

#### Scenario: Code for slot 3
- **WHEN** the window is for slot 3, the code bytes are `00 01 … 0f` and the device address is `192.168.1.50`
- **THEN** the QR code holds `http://192.168.1.50/#gm1.3.AAAQEAYEAUDAOCAJBIFQYDIOB4` and the text reads `3-AAAQE-AYEAU-DAOCA-JBIFQ-YDIOB-4`

### Requirement: A client pairs by proving it knows the code
`POST /api/pair` SHALL take the form fields `cid` (the slot), `cn` (16 client-chosen bytes as 32 lower-case hex characters), `name` (1 to 24 bytes of printable UTF-8) and `proof`, the lower-case hex of `HMAC-SHA256(code, "gm1-pair\n" + cid + "\n" + cn + "\n" + name)`. The request needs no token. It SHALL succeed only when a window is open, `cid` is its slot and `proof` matches, compared in constant time.

#### Scenario: Correct proof
- **WHEN** a client posts the right `cid`, a fresh `cn`, the name `bridge` and a matching `proof` while the window is open
- **THEN** the answer is 200 `{"cid":3}`

#### Scenario: Name with a control character
- **WHEN** a client posts a `name` that contains a line feed
- **THEN** the answer is 403

### Requirement: A successful pairing stores a derived key and ends the window
On success the display SHALL store the client under the window's slot with its name and the key `HMAC-SHA256(code, "gm1-key\n" + cid + "\n" + cn)`, clear that slot's replay window, close the pairing window and answer 200 with `{"cid":<slot>}`.

#### Scenario: Code is single-use
- **WHEN** a client has paired and the same `cid`, `cn`, `name` and `proof` are posted again
- **THEN** the answer is 403 and the stored client is unchanged

#### Scenario: Client appears on the panel
- **WHEN** a client pairs as `bridge` into slot 3
- **THEN** the panel lists slot 3 as `bridge`

### Requirement: A failed pairing changes nothing
A `POST /api/pair` that does not succeed SHALL be answered 403 and SHALL leave the pairing window as it was, open until its deadline. A method other than `POST` SHALL be answered 405.

#### Scenario: Wrong proof
- **WHEN** a client posts a `proof` that does not match
- **THEN** the answer is 403 and the right proof still pairs afterwards

#### Scenario: No window open
- **WHEN** a client posts to `/api/pair` and no pairing window is open
- **THEN** the answer is 403 and nothing is stored

### Requirement: Request token
A client SHALL identify itself with the token `v1.<cid>.<ctr>.<mac>`. `ctr` is a decimal number from 1 to 2^53 - 1 without leading zeros. `mac` is the lower-case hex of `HMAC-SHA256(key, "gm1\n" + boot + "\n" + cid + "\n" + ctr + "\n" + METHOD + "\n" + path)`, where `boot` is the value `GET /api/auth` reports, `METHOD` is the request method in upper case and `path` is the request path as the server decodes it, without the query string: percent-escapes resolved and `+` read as a space.

#### Scenario: Signed file request
- **WHEN** a paired client sends `GET /api/history/index.bin` with a token whose `mac` was computed with its key, the current `boot`, a counter it has not used and that method and path
- **THEN** the request is handled

#### Scenario: Query string is not signed
- **WHEN** a client signs `GET` and `/api/history/recent.bin` and requests `/api/history/recent.bin?limit=20`
- **THEN** the request is handled

#### Scenario: Plus sign in a path
- **WHEN** a client requests `/api/history/a+b.slog`
- **THEN** a token signed for `/api/history/a b.slog` passes the check, and one signed for `/api/history/a+b.slog` is answered 401 `bad-mac`

### Requirement: Where the token is carried
The token SHALL be read from the header `X-GM-Auth`, or from the query parameter `gm` when the header is absent. A request that carries both SHALL be refused as `malformed`. A WebSocket upgrade is signed as method `GET`.

#### Scenario: WebSocket from a browser
- **WHEN** a paired browser opens `/ws?gm=<token>` signed for `GET` and `/ws`
- **THEN** the upgrade is accepted

#### Scenario: Token in both places
- **WHEN** a request carries `X-GM-Auth` and a `gm` parameter
- **THEN** it is answered 401 `malformed`

### Requirement: Tokens are checked before any handler
The display SHALL check a token before any route handler, static file handler or WebSocket upgrade runs, and answer 401 with the reason as plain text at the first failure, in this order: `malformed` (does not parse), `bad-mac` (the slot holds no client, or the MAC does not match, compared in constant time), `replay`. A refused WebSocket upgrade SHALL NOT take a client slot.

#### Scenario: Tampered path
- **WHEN** a token signed for `/api/status` is sent with a request for `/api/settings`
- **THEN** the request is answered 401 `bad-mac`

#### Scenario: Revoked client
- **WHEN** a client that was revoked at the panel sends a correctly formed token for its old slot
- **THEN** the request is answered 401 `bad-mac`

#### Scenario: Refused upgrade
- **WHEN** a WebSocket upgrade is refused for its token
- **THEN** the answer is 401, no WebSocket client is created and connected clients are not disturbed

### Requirement: A counter is accepted once
The display SHALL keep, per client and in memory only, the 16 highest counters it has accepted, starting from zeros at boot and after that slot is paired. A counter SHALL be accepted when it is not among them and is greater than the smallest of them; it then replaces the smallest. The counter SHALL be recorded only after the `mac` has matched, so a request without the key cannot move the window.

#### Scenario: Replayed request
- **WHEN** a captured request is sent a second time
- **THEN** it is answered 401 `replay`

#### Scenario: Requests arrive out of order
- **WHEN** a client's requests with counters 10, 12 and 11 arrive in that order
- **THEN** all three are handled

#### Scenario: Forged token does not move the window
- **WHEN** someone without the key sends a token with a very large counter
- **THEN** it is answered 401 `bad-mac` and the client's later requests are still handled

### Requirement: The per-boot value ends old tokens at restart
The display SHALL draw 8 random bytes once per boot, when its web server starts and the radio is on, and report them as `boot` (16 lower-case hex characters). Because `boot` is part of every `mac`, tokens made before a restart SHALL fail with `bad-mac` afterwards.

#### Scenario: Token from before a restart
- **WHEN** a client reuses the `boot` it fetched before the display restarted
- **THEN** its request is answered 401 `bad-mac`, and succeeds after it fetches `boot` again

### Requirement: Which requests are checked
A request SHALL be treated as protected when its path is `/ws` or starts with `/api/`, except `/api/auth` and `/api/pair`. Every other path (the web UI's files, captive-portal probes) is public and SHALL be served without looking at any token. While the display is in setup access-point mode, no request SHALL be checked.

#### Scenario: Web UI files
- **WHEN** pairing is required and a browser with no key requests `/` or `/assets/app.js`
- **THEN** the files are served

#### Scenario: Setup access point
- **WHEN** the display is in setup access-point mode and pairing is required
- **THEN** `/api/settings` is handled without a token

### Requirement: The requirement is a switch, off by default
The display SHALL keep one setting, "require pairing", which is off until the owner turns it on. While it is off, a protected request without a token SHALL be handled and counted, and a protected request with a token SHALL still be checked and answered 401 when the check fails. While it is on, a protected request without a token SHALL be answered 401 `unpaired`.

#### Scenario: Existing client, switch off
- **WHEN** the switch is off and a client that knows nothing about pairing requests `/api/status` or opens `/ws`
- **THEN** the request is handled exactly as before this change, and the count of unsigned requests goes up by one

#### Scenario: Unsigned request, switch on
- **WHEN** the switch is on and a request for `/api/settings` carries no token
- **THEN** it is answered 401 `unpaired` and no setting is read or changed

#### Scenario: Bad token, switch off
- **WHEN** the switch is off and a request carries a token with a wrong `mac`
- **THEN** it is answered 401 `bad-mac`

### Requirement: Clients and the switch are managed only at the touch screen
The pairing panel SHALL list each paired client by slot and name with a control to revoke it, hold the "require pairing" switch, and show the number of unsigned protected requests since boot. Revoking SHALL take two taps on the same client. Revoking a client or changing the switch SHALL take effect for the next request. No HTTP or WebSocket request SHALL be able to list clients, revoke one or change the switch, and the settings API SHALL neither report nor accept any of this.

#### Scenario: Revoke
- **WHEN** the owner taps "Revoke" and then "Confirm" on a client
- **THEN** it disappears from the list and its next request is answered 401 `bad-mac`

#### Scenario: Settings API
- **WHEN** a client posts `requirePairing=0` to `/api/settings`
- **THEN** the switch does not change

### Requirement: The panel opens from the info screen's QR code
Tapping the QR code on the info screen SHALL open the pairing panel over the current screen. The panel SHALL close when the owner closes it or when the display changes to another screen, and closing it SHALL end an open pairing window.

#### Scenario: Open and close
- **WHEN** the owner taps the QR code on the info screen and later taps "Close"
- **THEN** the panel appears, and then the info screen is shown again

#### Scenario: Info screen visited twice
- **WHEN** the owner leaves the info screen, returns and taps the QR code once
- **THEN** one panel opens

### Requirement: Discovery
`GET /api/auth` SHALL answer, without a token, `{"id":…,"api":1,"auth":1,"required":…,"boot":…}`: `id` is the display's factory MAC address as 12 lower-case hex characters, `auth` is the version of this scheme, `required` is the switch and `boot` is the per-boot value. On a display that advertises itself over mDNS, the `_gaggimate._tcp` service SHALL carry the TXT records `id` (the same value) and `auth=1`.

#### Scenario: Client looks for the device after an address change
- **WHEN** a paired client browses `_gaggimate._tcp` and finds a service whose `id` is the one it paired with
- **THEN** it can fetch `/api/auth` there and sign requests with the key it already holds

### Requirement: The client list is stored apart from settings
The display SHALL store the switch and the 8 client records (name and key) in the NVS namespace `gm_clients`, written only when a client is paired or revoked or the switch changes. Data that cannot be read or has an unknown version SHALL load as no clients with the switch off, and the fact SHALL be logged. Replay windows, the per-boot value, the pairing window and the unsigned-request count SHALL be kept in memory only.

#### Scenario: Restart
- **WHEN** the display restarts with two clients paired and the switch on
- **THEN** both clients are still paired and the switch is still on

#### Scenario: Unreadable data
- **WHEN** the stored value is truncated
- **THEN** the display starts with no clients and the switch off

### Requirement: Handlers that receive a body check the token themselves
A route handler that is given body data before the server-wide check runs SHALL discard that data when the request's token is refused. This covers the profile image upload (see `web-request-policy`) and the Grind-by-Sync routes under `/api/v2/`. The token SHALL be checked once per request, whoever asks first. A grinder cannot sign requests, so Grind-by-Sync (off by default) does not work while pairing is required.

#### Scenario: Unsigned grinder start while pairing is required
- **WHEN** Grind-by-Sync is enabled, pairing is required and an unsigned `POST /api/v2/scripts/execute` asks to start a shot
- **THEN** no shot starts and the request is answered 401 `unpaired`

#### Scenario: Grinder with the switch off
- **WHEN** Grind-by-Sync is enabled and pairing is not required
- **THEN** the grinder's requests are handled as before

### Requirement: Surfaces this does not cover
The MQTT client and the HomeKit accessory SHALL NOT be affected by pairing or by the switch. Both are off by default; HomeKit has its own pairing and can change standby and the target temperature, and the MQTT client only publishes. Bodies, query strings and WebSocket messages are not signed, and the display serves plain HTTP: this capability keeps clients without a key out, and does not protect against someone who can read or alter traffic on the network.

#### Scenario: HomeKit with the switch on
- **WHEN** HomeKit is enabled and pairing is required
- **THEN** a paired HomeKit controller can still change the target temperature

### Requirement: Open WebSockets follow the switch and the client list
The display SHALL remember, for each open WebSocket, the client slot its upgrade was signed with, or that it was not signed. When "require pairing" is turned on, every WebSocket that was not signed SHALL be closed; when a client is revoked, every WebSocket signed by that client SHALL be closed. From that moment the display SHALL NOT act on a message from such a socket, whether or not the peer closes it. In setup access-point mode no socket is closed.

#### Scenario: Unsigned socket when the switch is turned on
- **WHEN** a WebSocket was opened without a token while pairing was not required, and the owner turns the requirement on
- **THEN** the socket is sent a close, and a command it sends afterwards is not acted on

#### Scenario: Signed socket when the switch is turned on
- **WHEN** a paired client has a WebSocket open and the owner turns the requirement on
- **THEN** that socket stays open and keeps working

#### Scenario: Revoked client's socket
- **WHEN** a paired client has a WebSocket open and the owner revokes it
- **THEN** the socket is sent a close and a command it sends afterwards is not acted on, while another client's socket keeps working

### Requirement: A change takes effect only when it is stored
A pairing, a revoke and a change of the switch SHALL take effect only after they have been written to storage. A pairing that cannot be stored SHALL be answered 500, SHALL NOT add the client, and SHALL leave the pairing window open. A revoke or a change of the switch that cannot be stored SHALL leave the client list and the switch as they were, and the panel SHALL say so.

#### Scenario: Storage fails during pairing
- **WHEN** a client posts a correct proof and the write to storage fails
- **THEN** the answer is 500, the client is not listed, and the same code still pairs once storage works

#### Scenario: Storage fails when the switch is turned on
- **WHEN** the owner turns the requirement on and the write to storage fails
- **THEN** the switch stays off, unsigned requests are still handled, and the panel shows that it could not be saved

### Requirement: Refusals do not show which slots are in use or whether pairing is open
A token for a slot that holds no client SHALL be answered `bad-mac`, after the same MAC computation as for a slot that holds one. `POST /api/pair` SHALL compute the proof comparison whether or not a pairing window is open and whichever slot is named.

#### Scenario: Token for an empty slot
- **WHEN** a request carries a well-formed token for a slot that holds no client
- **THEN** it is answered 401 `bad-mac`

### Requirement: Working copies of secrets are overwritten
The display SHALL overwrite its working copies of a client key and of the pairing code when it has finished with them, and SHALL keep the pairing code only in the pairing window and in what the screen shows while the window is open.

#### Scenario: After a pairing
- **WHEN** a client has paired
- **THEN** the handler's copy of the derived key has been overwritten before the request is answered
