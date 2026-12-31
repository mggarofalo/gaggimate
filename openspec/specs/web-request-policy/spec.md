# web-request-policy Specification

## Purpose

Defines which requests the display's web server refuses before any handler runs: requests from pages on other sites, settings requests with the wrong method, and oversized WebSocket messages. It is a fork addition; upstream accepts all of these. It is not authentication: a client that sends no `Origin` header is not checked here. Telling clients apart is `client-pairing`. The rule lives in `src/display/core/OriginPolicy.h` and is applied in `WebUIPlugin` and `WebSocketHandler`.

## Requirements

### Requirement: Refuse requests from other sites' pages
The web server SHALL answer 403 with the text `Origin not allowed` to any HTTP request or WebSocket upgrade whose `Origin` header names a host the device does not answer to, before any route handler runs. A request with no `Origin` header SHALL pass. An `Origin` without a scheme (such as `null`) SHALL be refused.

#### Scenario: Page on another site opens the WebSocket
- **WHEN** a page served from `http://evil.example` opens a WebSocket to the device
- **THEN** the upgrade is answered 403 and no command is handled

#### Scenario: Script with no Origin
- **WHEN** `curl` requests `/api/settings` with no `Origin` header
- **THEN** the request is handled normally

#### Scenario: Sandboxed page
- **WHEN** a request arrives with `Origin: null`
- **THEN** it is answered 403

### Requirement: Hosts the device answers to
The allowed hosts SHALL be the mDNS name, the mDNS name with `.local`, the device's Wi-Fi address, its access-point address while the access point is up, `localhost`, and the `allowedOrigin` setting when it is not empty. Hosts SHALL be compared without regard to letter case, and scheme and port SHALL NOT be compared.

#### Scenario: The device's own web UI
- **WHEN** the mDNS name is `gaggimate` and a request arrives with `Origin: http://GaggiMate.local`
- **THEN** it is handled

#### Scenario: Reverse proxy host
- **WHEN** `allowedOrigin` is `coffee.example.com` and a request arrives with `Origin: https://coffee.example.com`
- **THEN** it is handled

#### Scenario: Host that only starts with an allowed name
- **WHEN** the mDNS name is `gaggimate` and a request arrives with `Origin: http://gaggimate.local.evil.example`
- **THEN** it is answered 403

#### Scenario: Setup through the access point
- **WHEN** the access point is up and a request arrives with `Origin: http://4.4.4.1`
- **THEN** it is handled

#### Scenario: Access point address while the access point is down
- **WHEN** the display is on the home network, its access point is down, and a request arrives with `Origin: http://4.4.4.1`
- **THEN** it is answered 403

### Requirement: Profile image uploads check the origin themselves
The profile image upload SHALL discard body data from a request whose origin is not allowed or whose client-pairing token is refused (see `client-pairing`), because upload bodies arrive before the server-wide checks run. The token SHALL be checked once per request, so the upload's own check and the server-wide check do not count the same counter twice.

#### Scenario: Cross-site image upload
- **WHEN** a page on another site posts a profile image
- **THEN** nothing is written to storage and the request is answered 403

#### Scenario: Unpaired image upload while pairing is required
- **WHEN** pairing is required and a client posts a profile image with no token
- **THEN** nothing is written to storage and the request is answered 401

#### Scenario: Signed image upload
- **WHEN** a paired client posts a profile image with a valid token
- **THEN** the image is stored and the request is not refused as a replay

### Requirement: Settings accept only GET and POST
`/api/settings` SHALL answer 405 to any method other than GET and POST, and SHALL change nothing.

#### Scenario: PUT to settings
- **WHEN** a client sends `PUT /api/settings` with setting values
- **THEN** the server answers 405 and no setting changes

### Requirement: WebSocket messages are capped at 64 KiB
The WebSocket handler SHALL close a client with code 1009 when a frame declares a length over 65536 bytes, and SHALL buffer none of it.

#### Scenario: Oversized message
- **WHEN** a client starts a frame that declares 1 MiB
- **THEN** the connection is closed with 1009 and nothing is buffered for it

#### Scenario: Profile save
- **WHEN** a client sends a profile save of a few kilobytes
- **THEN** it is handled

### Requirement: Grind-by-Sync body handlers check the origin themselves
The Grind-by-Sync routes that receive a body (`/api/v2/` routes, off by default) SHALL discard body data from a request whose origin is not allowed, because bodies arrive before the server-wide check runs. The request SHALL then be answered 403 by that check. A grinder sends no `Origin` header and is not affected.

#### Scenario: Cross-site grinder start
- **WHEN** Grind-by-Sync is enabled and a page on another site posts to `/api/v2/scripts/execute` asking to start a shot
- **THEN** no shot starts and the request is answered 403

#### Scenario: Grinder request
- **WHEN** Grind-by-Sync is enabled and a grinder posts to `/api/v2/scripts/execute` with no `Origin` header
- **THEN** the request is handled as before
