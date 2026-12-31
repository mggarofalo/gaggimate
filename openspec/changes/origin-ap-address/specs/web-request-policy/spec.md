## MODIFIED Requirements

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
