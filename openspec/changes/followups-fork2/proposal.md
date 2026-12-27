## Why

Two gaps were left after the first fork release (`v1.10.0-fork1`):

- Shot-history requests (`req:history:delete`, `req:history:notes:get`, `req:history:notes:save`) take the shot id from the client and use it unchecked. The delete handler puts the text into a path (`/h/<id>.slog`), so `../x` removes a `.slog` file outside the history folder. The other paths go through `toInt()`, which turns anything that is not a number into `0`, so a request with id `abc` deletes the index entry and notes of shot 0.
- The web UI's release-notes panel reads `jniebuhr/gaggimate` on GitHub whatever the firmware was built for. A fork build updates from the fork's releases, so the panel shows notes for a release the device will never install.

## What Changes

- A shot id from a request must be 1 to 9 decimal digits. The three shot-history requests that take an id answer with an error for anything else and touch no file and no index entry. The rule is in a new header, `src/display/core/ShotId.h`, with a native test.
- The web UI reads release notes from the repository named by `GM_RELEASE_REPO` in `platformio.ini`, the same flag the firmware's update check uses. Without the flag it reads upstream's, as before.

Runs on the display only (firmware and its web UI). `PROTOCOL_VERSION` does not change; the controller is untouched.

Out of scope:

- The GitHub link in the navigation stays on `jniebuhr/gaggimate`: it is the project's home (documentation, community, attribution under CC BY-NC-SA), not where this build's releases come from.
- The native app's web-bundle updates (`web/src/app/updates.js`) stay on upstream's releases. The store app is built by upstream and the fork builds no app.
- Files served under `/api/history/` (static file serving, upstream behaviour).

Upstream candidates: the shot-id check is (it fixes the shot-0 bug for everyone). The release-notes change is too, as the web half of the `GM_RELEASE_REPO` flag, if upstream takes the flag.

## Capabilities

### New Capabilities
- `shot-ids`: which shot ids the shot-history requests accept, and what happens to a request with any other id.

### Modified Capabilities
- `release-channel`: the web UI's release notes come from the same repository as the firmware's updates.

## Impact

- New: `src/display/core/ShotId.h`, `test/test_shot_id/`, `web/scripts/release-repo.mjs`, `web/test/release-repo.test.js`.
- Edited upstream files: `src/display/plugins/ShotHistoryPlugin.cpp` (`handleRequest`), `web/vite.config.js` (one `define`), `web/src/pages/Settings/PatchNotes.jsx` (the `API` constant), `platformio.ini` (the new suite in the comment above `[env:native]`).
- The web UI sends ids it read from the shot index, which are numbers, so it is unaffected.
