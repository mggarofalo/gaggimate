## ADDED Requirements

### Requirement: A hold on start asks before it flushes
A long press on the brew page's start control SHALL open the flush caution where upstream starts the flush. The flush SHALL start only from the caution's "Flush". With a flush duration of 0 the owner holds the caution's "Flush" for as long as the flush should run.

#### Scenario: Hold on start
- **WHEN** the brew page is shown with nothing running and the owner holds the start control
- **THEN** the flush caution is shown and nothing is pumped

#### Scenario: Then Flush
- **WHEN** the caution was opened by a hold and the owner taps "Flush" more than 700 ms after it opened
- **THEN** the flush runs
