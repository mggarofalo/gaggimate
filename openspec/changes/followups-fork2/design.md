## Context

Shot ids come from a counter in settings (`historyIndex`), are stored as `uint32_t` in the index, and name files as the number padded to six digits (`/h/000042.slog`, `/h/000042.json`). The web UI sends the number from the index; older notes files used the unpadded number.

The web UI is built by Vite (`scripts/build_webui.sh`) before PlatformIO compiles the firmware, so a PlatformIO build flag is not visible to it by itself.

## Decisions

**Parse, don't validate.** `shot_id::parse(text, id)` returns the number, and `handleRequest` builds every path from that number. The text from the request never reaches a path. One guard at the top of `handleRequest` covers the three request types that carry an id.

**1 to 9 digits.** Nine digits always fit in `uint32_t` and in the 32-bit `long` that `String::toInt()` returns on the ESP32, so no overflow check is needed. A counter that starts at 0 and adds one per shot does not reach 10^9. Leading zeros are accepted, since the padded form (`000042`) is how the files are named.

**An invalid id is an error response** (`"error": "Invalid shot id"`), the shape the delete handler already uses for a failed delete.

**The web UI reads the flag from `platformio.ini`.** `web/scripts/release-repo.mjs` extracts `GM_RELEASE_REPO` from the file's text (default `jniebuhr/gaggimate`), and `vite.config.js` passes it to the bundle as `import.meta.env.RELEASE_REPO`. Alternatives: a second constant in the web sources (two places to change, and they can disagree); having the device report its release repository over the API (more firmware for the same result, and the native app has no device to ask at build time).

## Upstream files edited

- `src/display/plugins/ShotHistoryPlugin.cpp`: the guard has to sit where the request is handled.
- `web/vite.config.js`: build-time values are defined there; one line plus an import.
- `web/src/pages/Settings/PatchNotes.jsx`: the `API` constant, one line.
- `platformio.ini`: the comment that lists native suites.

## Risks

- The regular expression in `release-repo.mjs` depends on how the flag is written in `platformio.ini`. A test reads the real file and expects the fork's repository, so a rebase that changes the line fails CI and does not silently fall back to upstream.
