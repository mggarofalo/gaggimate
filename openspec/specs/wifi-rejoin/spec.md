# wifi-rejoin Specification

## Purpose

Defines what a display with stored Wi-Fi credentials does after it misses the join window at boot. Upstream waits about 10 s for an address, then starts the setup access point and does not try the home network again until it is restarted; on 2026-12-31 a slow address left the real display unreachable at its normal address until it was reset. The fork keeps trying from setup mode, and on joining turns the access point off and carries on as after a join at boot, without changing which requests are admitted. The rule for when to try is in `src/display/core/WifiRejoin.h`; `src/display/core/ControllerWifiRejoin.cpp` applies it.

## Requirements

### Requirement: A display with credentials keeps trying after it misses the join window
A display that has a stored Wi-Fi network name and password, and that started its setup access point because no address arrived in the join window at boot, SHALL start a new attempt to join that network every 30 s, counted from the end of the join window and then from each attempt, until the station has an address. The rule is in `src/display/core/WifiRejoin.h`.

#### Scenario: Slow first join
- **WHEN** credentials are stored, the station has no address at the end of the join window, and the network answers 40 s later
- **THEN** the display is on the home network without a restart, at the latest one attempt (30 s) plus the time a join takes after the network answers

#### Scenario: Attempts are 30 s apart
- **WHEN** the display is in setup mode with credentials and an attempt started 29 s ago
- **THEN** no attempt starts; one second later an attempt starts

#### Scenario: Wrong credentials
- **WHEN** the stored password is wrong
- **THEN** every attempt fails, the setup access point stays up, and the display is set up through it as before

### Requirement: A display without credentials does not try
A display that started its setup access point because no network name or no password is stored SHALL NOT attempt to join a network. It SHALL NOT attempt either when it joined at boot.

#### Scenario: New display
- **WHEN** no credentials are stored and the display has been in setup mode for an hour
- **THEN** it has made no attempt to join a network

### Requirement: Attempts wait for a client on the access point and for a firmware update
The display SHALL NOT start an attempt while at least one client is associated with the setup access point, or while a firmware update runs. When neither holds any longer, the next attempt SHALL start as soon as 30 s have passed since the last one.

#### Scenario: Someone is using setup
- **WHEN** a phone is associated with the setup access point for five minutes
- **THEN** no attempt starts in those five minutes, and the wizard's network scan is not disturbed by one

#### Scenario: The client leaves
- **WHEN** the last client leaves the access point and the last attempt was more than 30 s ago
- **THEN** an attempt starts at once

### Requirement: Joining late leaves setup mode
When the station gets an address while the display is in setup mode, the display SHALL turn the setup access point and the captive-portal DNS off, start time sync, turn the station's automatic reconnection on, and announce the connection as it does after a join at boot. It SHALL make no further attempts of this kind; a network lost after the join is the station watchdogs' case.

#### Scenario: Captive DNS
- **WHEN** the display has left setup mode
- **THEN** it no longer answers DNS queries

#### Scenario: Address lost before it is acted on
- **WHEN** the station gets an address and loses it before the display has acted on it
- **THEN** the display stays in setup mode with its access point up, and attempts continue

### Requirement: After a late join the display is as after a join at boot
After leaving setup mode the display SHALL behave as one that joined at boot: mDNS and (when enabled) HomeKit and MQTT start, the touch screen shows the home network and the device's address instead of the access point's join code, settings report `apMode` false, and `req:wifi:scan` is refused.

#### Scenario: Reachable at the station address
- **WHEN** the station gets an address in setup mode
- **THEN** the web server answers on that address, settings report `apMode` false, and the status reports no access-point address

### Requirement: Leaving setup mode does not change which requests are admitted
Leaving setup mode SHALL NOT change the outcome of the client-pairing check or of the origin check for any request (see `client-pairing` and `web-request-policy`): a request that was refused in setup mode is refused after the join, and one that was handled is handled. The per-boot value SHALL NOT be redrawn, so a paired client's key and counter remain good.

#### Scenario: Pairing required, unsigned
- **WHEN** pairing is required and `/api/settings` is requested without a token, before the join and after it
- **THEN** both are answered 401 `unpaired`

#### Scenario: Pairing required, paired client
- **WHEN** pairing is required and a client paired in setup mode signs a request after the join with the `boot` value it already has
- **THEN** the request is handled

#### Scenario: Foreign origin
- **WHEN** a request arrives with `Origin: http://evil.example`, before the join and after it
- **THEN** both are answered 403
