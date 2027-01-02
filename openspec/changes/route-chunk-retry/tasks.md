## 1. The retry rule

- [x] 1.1 `web/src/utils/chunkRetry.js`: `loadWithRetry` calls a loader again after each wait and gives the last error when every attempt fails; `web/test/chunk-retry.test.js`

## 2. Pages and tabs

- [x] 2.1 `scripts/web_routes_simtest.py`: a browser against the simulator opens every route, loses a page's first transfer, and loses every transfer of a page and of a Settings tab; it fails on the loader as it is
- [x] 2.2 `web/src/utils/lazyRoute.jsx` and `web/src/components/RouteLoadError.jsx`; `web/src/index.jsx` and `web/src/pages/Settings/index.jsx` import it in place of `preact-iso/lazy`; the browser test passes
- [x] 2.3 FORK.md: the new files, the two edited upstream files, and how to run the browser test

## 3. Checks

- [x] 3.1 The checks in FORK.md under "CI"; `openspec validate route-chunk-retry --strict`
