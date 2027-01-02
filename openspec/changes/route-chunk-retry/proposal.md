## Why

On 2 January 2027, after an update to v1.10.0-fork10, Settings would not open in the web UI. The browser's console said `Failed to fetch dynamically imported module: …/assets/BUIifSLQ.js`, and the page showed the navigation with nothing beside it.

The web UI loads each page, and each Settings tab after the first, as its own file the first time it is opened. The display had stopped sending that file partway (it dropped off the network for about 18 seconds, which a separate change looks into), so the import failed. The loader (`preact-iso/lazy`) asks for a file once and keeps the result, failed or not. So one lost transfer left the page empty until a full reload, with nothing on screen to say so. It shows most after an update, because every file has a new name and none is in the browser's cache.

## What Changes

- A page or Settings tab whose file fails to load is asked for again, twice, after 1 and 3 seconds. A stylesheet that failed with it is asked for again first, because Vite's own loader never does.
- When every attempt fails, the page area says so and offers a Reload button. The navigation keeps working.
- A browser test against the simulator, run by hand, covers both and opens every route.

Not in this change:
- Why the display stopped sending. Measured on the machine, it answered neither pings nor new connections for about 18 seconds each time; that is firmware work with its own change.
- A transfer that hangs without failing. The import cannot be timed out from the page, so the retry starts only when the browser or a proxy in between gives up on the first request.
- The first file of the web UI (`index.html` and the script it names). If that fails the browser has nothing to run.
- Translations. The notice is in English only, as the fork's other notices are (`PairingPrompt`, `BoilerFaultBanner`), so no upstream catalog is edited.

Runs in the web UI, served by the display. `PROTOCOL_VERSION` does not change.

Upstream candidate: yes. The loader's behaviour is upstream's, and nothing in the fix depends on the fork.

## Capabilities

### New Capabilities
- `web-route-loading`: what the web UI does when the code of a page or tab fails to load.

### Modified Capabilities

None.

## Impact

- New: `web/src/utils/chunkRetry.js`, `web/src/utils/lazyRoute.jsx`, `web/src/components/RouteLoadError.jsx`, `web/test/chunk-retry.test.js`, `scripts/web_routes_simtest.py`.
- Upstream files edited: `web/src/index.jsx` and `web/src/pages/Settings/index.jsx`, one import line each.
- FORK.md.
