## ADDED Requirements

### Requirement: Grind-by-Sync body handlers check the origin themselves
The Grind-by-Sync routes that receive a body (`/api/v2/` routes, off by default) SHALL discard body data from a request whose origin is not allowed, because bodies arrive before the server-wide check runs. The request SHALL then be answered 403 by that check. A grinder sends no `Origin` header and is not affected.

#### Scenario: Cross-site grinder start
- **WHEN** Grind-by-Sync is enabled and a page on another site posts to `/api/v2/scripts/execute` asking to start a shot
- **THEN** no shot starts and the request is answered 403

#### Scenario: Grinder request
- **WHEN** Grind-by-Sync is enabled and a grinder posts to `/api/v2/scripts/execute` with no `Origin` header
- **THEN** the request is handled as before
