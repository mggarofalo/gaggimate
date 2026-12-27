## MODIFIED Requirements

### Requirement: Which requests are checked
A request SHALL be treated as protected when its path is `/ws` or starts with `/api/`, except `/api/auth` and `/api/pair`. Every other path (the web UI's files, captive-portal probes) is public and SHALL be served without looking at any token. Setup access-point mode SHALL make no difference: the same requests are protected there, and "require pairing" decides as it does on the home network.

#### Scenario: Web UI files
- **WHEN** pairing is required and a browser with no key requests `/` or `/assets/app.js`
- **THEN** the files are served

#### Scenario: Setup access point
- **WHEN** the display is in setup access-point mode, pairing is required, and `/api/settings` is requested without a token
- **THEN** the answer is 401 `unpaired`

#### Scenario: Setup access point, paired client
- **WHEN** the display is in setup access-point mode, pairing is required, and a paired client signs a request for `/api/settings`
- **THEN** the request is handled

#### Scenario: Setup access point, pairing not required
- **WHEN** the display is in setup access-point mode, pairing is not required, and `/api/settings` is requested without a token
- **THEN** the request is handled and counted as unsigned

#### Scenario: Pairing on the setup access point
- **WHEN** the display is in setup access-point mode, pairing is required, and the owner opens a pairing window at the touch screen
- **THEN** a client that redeems the code through `/api/pair` on the access point's address is paired, and its signed requests are handled

### Requirement: Open WebSockets follow the switch and the client list
The display SHALL remember, for each open WebSocket, the client slot its upgrade was signed with, or that it was not signed. When "require pairing" is turned on, every WebSocket that was not signed SHALL be closed; when a client is revoked, every WebSocket signed by that client SHALL be closed. From that moment the display SHALL NOT act on a message from such a socket, whether or not the peer closes it. This applies in setup access-point mode as it does on the home network.

#### Scenario: Unsigned socket when the switch is turned on
- **WHEN** a WebSocket was opened without a token while pairing was not required, and the owner turns the requirement on
- **THEN** the socket is sent a close, and a command it sends afterwards is not acted on

#### Scenario: Signed socket when the switch is turned on
- **WHEN** a paired client has a WebSocket open and the owner turns the requirement on
- **THEN** that socket stays open and keeps working

#### Scenario: Revoked client's socket
- **WHEN** a paired client has a WebSocket open and the owner revokes it
- **THEN** the socket is sent a close and a command it sends afterwards is not acted on, while another client's socket keeps working

#### Scenario: Unsigned socket on the setup access point
- **WHEN** the display is in setup access-point mode, pairing is required, and a WebSocket upgrade arrives without a token
- **THEN** the upgrade is refused
