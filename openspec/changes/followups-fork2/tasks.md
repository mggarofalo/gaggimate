## 1. Shot ids

- [x] 1.1 Add `src/display/core/ShotId.h` (`shot_id::parse`) and `test/test_shot_id/`; name the suite in the comment above `[env:native]` in `platformio.ini`
- [x] 1.2 In `ShotHistoryPlugin::handleRequest`, refuse `req:history:delete`, `req:history:notes:get` and `req:history:notes:save` with an invalid id, and build the delete path from the parsed number
- [x] 1.3 Exercise the rule in the simulator: valid and invalid ids over the WebSocket, checking the files under `sim_data`

## 2. Release notes

- [x] 2.1 Add `web/scripts/release-repo.mjs` and `web/test/release-repo.test.js`
- [x] 2.2 Define `import.meta.env.RELEASE_REPO` in `web/vite.config.js` and use it in `PatchNotes.jsx`
- [x] 2.3 Check the built bundle names the fork's repository

## 3. Fork bookkeeping

- [x] 3.1 List the new paths and edited upstream files in FORK.md
