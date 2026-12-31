## ADDED Requirements

### Requirement: A report that shows a trip is the controller's thermal error
When a sensor report's diagnostics carry a trip reason other than 0, or fault value 4, and the display does not hold error 4, the display SHALL act as it does when the controller reports error 4: it holds the error, goes to standby and tells its plugins, so the flight recorder runs. A lost Error frame therefore cannot hide a trip. The rule is `showsTrip` in `src/display/core/BoilerReport.h`.

#### Scenario: Error frame lost
- **WHEN** the display holds no error and a report arrives with trip reason 1
- **THEN** the display holds error 4 and is in standby

#### Scenario: Latch tripped, reason not yet set
- **WHEN** the display holds no error and a report arrives with faults 4 and trip reason 0
- **THEN** the display holds error 4

#### Scenario: Error already held
- **WHEN** the display holds error 4 and further reports show the trip
- **THEN** nothing changes and its plugins are not told again

#### Scenario: Failed reads only
- **WHEN** a report arrives with faults 1 and trip reason 0
- **THEN** the display holds no error

#### Scenario: Stock controller
- **WHEN** a report carries no diagnostics
- **THEN** the display's error is unchanged
