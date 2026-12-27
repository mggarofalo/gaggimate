## ADDED Requirements

### Requirement: The web UI pairs a browser from the QR code's address
When the web UI is opened at an address whose fragment is `#gm1.<slot>.<CODE>`, it SHALL remove the fragment from the address bar and from the current history entry before it sends any request, and then pair the browser with that code under a name it derives from the browser (for example `Safari on iPhone`). The same SHALL happen when the fragment changes to that form while the page is open. A fragment of any other form SHALL be left alone.

#### Scenario: Phone scans the QR code
- **WHEN** a phone's camera opens `http://192.168.1.50/#gm1.3.AAAQEAYEAUDAOCAJBIFQYDIOB4` while the pairing window for slot 3 is open
- **THEN** the address bar shows `http://192.168.1.50/`, the browser is paired as slot 3, and the dashboard loads with signed requests

#### Scenario: The code no longer works
- **WHEN** the address is opened after the pairing window has closed
- **THEN** the fragment is still removed, the pairing dialog says the code was not accepted, and a key the browser already held is kept

### Requirement: The web UI pairs a browser from a typed code
The web UI SHALL offer a pairing dialog that takes the code as the panel shows it (`<slot>-<CODE>`, in either letter case, with or without its dashes, with spaces anywhere), or the QR code's whole address, and a name of 1 to 24 bytes with no control characters, filled in with the derived name. It SHALL refuse a code that is not well formed without sending a request. After a successful pairing it SHALL reload the page, so every request and the WebSocket start again signed.

#### Scenario: Typed on a desktop browser
- **WHEN** the owner types `3-aaaqe ayeau daoca jbifq ydiob 4` and the pairing window for slot 3 is open
- **THEN** the browser is paired as slot 3 and the page reloads

#### Scenario: Mistyped code
- **WHEN** the owner enters a code with 25 characters
- **THEN** the dialog says the code is not complete and no request is sent

#### Scenario: Wrong or expired code
- **WHEN** `POST /api/pair` is answered 403
- **THEN** the dialog says the code was not accepted and stays open for another try

### Requirement: The web UI signs its requests when the browser is paired
While the browser holds a key for the display it is talking to, the web UI SHALL add an `X-GM-Auth` token to every request it sends to a protected path on its own origin, and SHALL open its WebSocket with the token in the `gm` parameter. The counter SHALL be the larger of the clock in milliseconds and the last counter plus one. It SHALL NOT add a token to a request for a public path or for another origin.

#### Scenario: Dashboard with pairing required
- **WHEN** a paired browser loads the dashboard while pairing is required
- **THEN** its settings request, its shot history requests and its WebSocket are accepted, and the panel's count of unsigned requests does not go up

#### Scenario: Request to another site
- **WHEN** the web UI fetches release notes from `api.github.com`
- **THEN** the request carries no token

#### Scenario: Path with a plus sign
- **WHEN** the web UI requests `/api/history/a+b.slog`
- **THEN** the token is signed for `/api/history/a b.slog`, as the server decodes it

### Requirement: A paired browser never sends an unsigned request
A browser that holds a key SHALL NOT send a protected request or open its WebSocket without a token, even when the display has not yet answered `/api/auth`. Until it has, the token is made with an empty per-boot value, which the display refuses, and the refusal makes the web UI ask.

#### Scenario: Display away when the page asked
- **WHEN** a paired browser could not reach `/api/auth` and its WebSocket reconnects while pairing is not required
- **THEN** the display's count of unsigned requests does not go up, and the socket opens on the attempt after the display answers

### Requirement: The signature does not depend on the origin
The web UI SHALL compute the signature with the same code on every origin, without the browser's `crypto.subtle`, which does not exist on a plain `http://` address. That code SHALL be checked against `test/client_auth_vectors.json`.

#### Scenario: Plain HTTP address
- **WHEN** the web UI is opened at `http://192.168.1.50`
- **THEN** it pairs and signs as it does on an `https://` address

### Requirement: The web UI retries a refused request once
When a signed request is answered 401, the web UI SHALL fetch `/api/auth` again and send the request once more with the new `boot` and a new counter. When the WebSocket closes without having opened, it SHALL fetch `/api/auth` again before the next attempt. A second 401 SHALL be passed to the caller and SHALL put the web UI in the refused state.

#### Scenario: Display restarted
- **WHEN** the display restarts while a paired browser has the web UI open
- **THEN** the browser's next request succeeds after one extra request for `/api/auth`, and no dialog is shown

#### Scenario: Revoked browser
- **WHEN** the owner revokes the browser at the panel and the browser sends a request
- **THEN** the request is refused twice and the web UI shows that the display no longer accepts this browser

### Requirement: The web UI says when the display refuses the browser
The web UI SHALL show the pairing dialog, with the reason in plain words and where the code is found (the info screen's QR code, then "Pair"), when a request without a token is answered 401, and when a signed request is refused after the retry. In the second case the text SHALL differ for `replay`, which points at the browser's clock, and the dialog SHALL also offer to forget the key.

#### Scenario: Unpaired browser, pairing required
- **WHEN** a browser with no key opens the web UI while pairing is required
- **THEN** the page loads and the dialog says the machine requires pairing

#### Scenario: Forgetting a refused key while pairing is not required
- **WHEN** a revoked browser chooses to forget its key and pairing is not required
- **THEN** the page reloads and works without signing

### Requirement: The browser's key is kept in localStorage
The web UI SHALL store the client record (the display's `id`, the slot, the name and the key) in `localStorage` under one entry per origin, and SHALL NOT store the pairing code. It SHALL use the key only when the `id` that `/api/auth` reports is the one stored with it.

#### Scenario: Same origin, different display
- **WHEN** the stored record names another display's `id`
- **THEN** the web UI sends no token and treats the browser as not paired

#### Scenario: Two origins
- **WHEN** a browser is paired at `http://192.168.1.50` and then opens the web UI through `https://coffee.example.com`
- **THEN** it has no key there and pairs again, taking a second slot

### Requirement: Who can read the browser's key
The key in `localStorage` SHALL be treated as readable by any script that runs on that origin, any browser extension with access to the page and anyone with access to the browser's profile. The browser offers no stronger store on a plain `http://` address. The web UI SHALL therefore load no script from another site.

#### Scenario: Page scripts
- **WHEN** the web UI is built
- **THEN** every script it loads is served by the display itself

### Requirement: Settings shows whether the browser is paired
The System tab of the web UI's settings SHALL show whether this browser holds a key, and its slot and name when it does, with a control that opens the pairing dialog and one that forgets the key. This is how a browser is paired by typing while pairing is not yet required.

#### Scenario: Pairing ahead of the switch
- **WHEN** pairing is not required and the owner chooses "Pair this browser" in Settings, System
- **THEN** the pairing dialog opens, and after pairing the card shows the slot and name

### Requirement: A browser without a key behaves as before
While the browser holds no key and its address has no pairing fragment, the web UI SHALL send the same requests as it did before this change, with no token and no request for `/api/auth`, until a request is answered 401 or its WebSocket closes without having opened.

#### Scenario: Switch off, browser never paired
- **WHEN** pairing is not required and a browser that was never paired uses the web UI
- **THEN** every request is handled as before and no pairing dialog appears
