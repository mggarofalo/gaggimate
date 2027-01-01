## RENAMED Requirements

- FROM: `### Requirement: The heater on-fraction is measured at the pin`
- TO: `### Requirement: The heater on-fraction is what the firmware commanded at the pin`

## ADDED Requirements

### Requirement: Heater figures are named as commands
The on-fraction and the published heater power record what the firmware commanded. Neither board measures the element's current, so an element powered by another path (a switch wired around the relay, a relay failed closed) shows an on-fraction of 0. Wherever the fork shows or stores these figures it SHALL name them as commands: the dashboard tile is "Heater Command", translated in every catalogue. The names of status fields and of the bridge's metrics do not change.

#### Scenario: Element powered around the relay
- **WHEN** the pin has been off for the last four reports and the element is powered through the front-panel steam switch
- **THEN** the on-fraction is 0

#### Scenario: Dashboard tile
- **WHEN** the dashboard shows the heater tile
- **THEN** its label is "Heater Command"

### Requirement: The display publishes the switch inputs and the valve command
The display SHALL add an object `io` to every fast `evt:status` frame on `/ws`: `bs` and `ss`, the brew and steam switch inputs of the controller board as it last reported them (1 on, 0 off), and `v`, 1 when the display commands the brew valve open. The controller reports a switch when it changes, so `bs` and `ss` SHALL be null from the moment the link comes up until that switch has been reported. Nothing reports the valve's real state.

#### Scenario: Link just up
- **WHEN** the controller has connected and neither switch has changed since
- **THEN** `io` is `{"bs":null,"ss":null,"v":0}`

#### Scenario: Steam switch turned on
- **WHEN** the controller reports the steam switch pressed
- **THEN** `io.ss` is 1, and 0 after it reports it released

#### Scenario: Controller reconnects
- **WHEN** the link to the controller drops and comes back
- **THEN** `bs` and `ss` are null again until each switch is reported
