# settings-secrets Specification

## Purpose

Defines how the settings API treats stored secrets: the Wi-Fi password, the access-point password and the MQTT (Home Assistant) password. Upstream returned them in clear; the fork never sends them off the device. The code is in `WebUIPlugin::handleSettings`.

## Requirements

### Requirement: Stored secrets are never returned
A response from `/api/settings` SHALL give `wifiPassword`, `apPassword` and `haPassword` as the placeholder `---unchanged---` when a value is stored, and as an empty string when none is, in every Wi-Fi mode.

#### Scenario: Read with a Wi-Fi password stored
- **WHEN** a client reads `/api/settings` and a Wi-Fi password is stored
- **THEN** `wifiPassword` is `---unchanged---`

#### Scenario: Read with no MQTT password
- **WHEN** a client reads `/api/settings` and no MQTT password is stored
- **THEN** `haPassword` is an empty string

### Requirement: Sending the placeholder back keeps the stored secret
A settings write SHALL leave a secret unchanged when its field is absent or equals `---unchanged---`, and SHALL store any other value. A new access-point password SHALL also meet the existing minimum length, or it is ignored.

#### Scenario: Form saved without retyping
- **WHEN** a client posts settings with `haPassword` set to `---unchanged---`
- **THEN** the stored MQTT password is unchanged

#### Scenario: New password
- **WHEN** a client posts settings with `wifiPassword` set to `new-secret`
- **THEN** `new-secret` is stored

#### Scenario: Clearing a password
- **WHEN** a client posts settings with `haPassword` set to an empty string
- **THEN** the stored MQTT password is cleared
