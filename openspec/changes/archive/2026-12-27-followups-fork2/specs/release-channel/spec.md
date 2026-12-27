## ADDED Requirements

### Requirement: The web UI's release notes follow the release repository
The release-notes panel in the web UI SHALL read releases and commits from the repository named by `GM_RELEASE_REPO` in `platformio.ini`, so the notes shown are for the release the display would install. Without the flag it SHALL read `jniebuhr/gaggimate`.

#### Scenario: Fork build shows the fork's notes
- **WHEN** the release notes are opened in a web UI built from `downstream`
- **THEN** it requests `https://api.github.com/repos/mggarofalo/gaggimate/releases/latest`

#### Scenario: Build without the flag
- **WHEN** the web UI is built from a `platformio.ini` without `GM_RELEASE_REPO`
- **THEN** the release notes are read from `jniebuhr/gaggimate`, as before
