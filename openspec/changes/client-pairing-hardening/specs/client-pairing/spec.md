## ADDED Requirements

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

## MODIFIED Requirements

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

### Requirement: Clients and the switch are managed only at the touch screen
The pairing panel SHALL list each paired client by slot and name with a control to revoke it, hold the "require pairing" switch, and show the number of unsigned protected requests since boot. Revoking SHALL take two taps on the same client. Revoking a client or changing the switch SHALL take effect for the next request. No HTTP or WebSocket request SHALL be able to list clients, revoke one or change the switch, and the settings API SHALL neither report nor accept any of this.

#### Scenario: Revoke
- **WHEN** the owner taps "Revoke" and then "Confirm" on a client
- **THEN** it disappears from the list and its next request is answered 401 `bad-mac`

#### Scenario: Settings API
- **WHEN** a client posts `requirePairing=0` to `/api/settings`
- **THEN** the switch does not change

### Requirement: The per-boot value ends old tokens at restart
The display SHALL draw 8 random bytes once per boot, when its web server starts and the radio is on, and report them as `boot` (16 lower-case hex characters). Because `boot` is part of every `mac`, tokens made before a restart SHALL fail with `bad-mac` afterwards.

#### Scenario: Token from before a restart
- **WHEN** a client reuses the `boot` it fetched before the display restarted
- **THEN** its request is answered 401 `bad-mac`, and succeeds after it fetches `boot` again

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
