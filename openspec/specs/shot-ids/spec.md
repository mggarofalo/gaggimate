# shot-ids Specification

## Purpose

Defines which shot ids the shot-history requests accept. The id names the shot's log and notes on storage and its entry in the shot index, and upstream used the text from the request unchecked: `../x` reached a file outside the history folder, and text that is not a number was read as shot 0. The rule is in `src/display/core/ShotId.h` and is applied in `ShotHistoryPlugin::handleRequest`.

## Requirements

### Requirement: A shot id is a decimal number
A shot id in a shot-history request SHALL be 1 to 9 characters, each a decimal digit. Leading zeros SHALL be accepted and name the same shot as the number without them. The rule is in `src/display/core/ShotId.h`.

#### Scenario: Id from the shot index
- **WHEN** an id is `42`
- **THEN** it is valid and names shot 42

#### Scenario: Padded id
- **WHEN** an id is `000042`
- **THEN** it is valid and names shot 42

#### Scenario: Path traversal
- **WHEN** an id is `../000042`
- **THEN** it is not valid

#### Scenario: Not a number
- **WHEN** an id is `abc`, empty or missing
- **THEN** it is not valid

#### Scenario: Too long
- **WHEN** an id has 10 digits
- **THEN** it is not valid

### Requirement: Requests with an invalid shot id fail without touching storage
Deleting a shot, reading its notes and saving its notes with an invalid id SHALL answer with an error, and SHALL NOT open, create, rename or remove any file or change the shot index.

#### Scenario: Delete with a traversal id
- **WHEN** a client sends `req:history:delete` with id `../p/x`
- **THEN** the response carries an error and no file is removed

#### Scenario: Delete with text for an id
- **WHEN** a client sends `req:history:delete` with id `abc`
- **THEN** the response carries an error and shot 0 keeps its log, notes and index entry

#### Scenario: Save notes with an invalid id
- **WHEN** a client sends `req:history:notes:save` with id `1/../2`
- **THEN** the response carries an error and no notes file is written
