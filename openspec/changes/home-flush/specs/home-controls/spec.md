## ADDED Requirements

### Requirement: Flush has a button on the brew page that asks first
The brew page SHALL show a Flush button on the left, level with the adjust button, with the caption "Flush", in the warning colour while "Flush recommended" is among the warnings. A tap SHALL open the flush caution of `flush-from-confirm` and SHALL NOT start the pump. While a process is active it SHALL be dimmed and ignore taps. No side button or dot SHALL show while the caution is up.

#### Scenario: Tap
- **WHEN** the brew page is shown with nothing running and the owner taps Flush
- **THEN** the flush caution is shown and nothing is pumped

#### Scenario: Flush recommended
- **WHEN** the brew page is shown and "Flush recommended" is among the warnings
- **THEN** the Flush button is amber

#### Scenario: After a flush
- **WHEN** a flush has run and the brew page is shown again
- **THEN** the Flush button is no longer amber

#### Scenario: Caution up
- **WHEN** the flush caution is shown
- **THEN** no side button and no dot is shown
