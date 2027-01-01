## 1. Refactoring (what the user sees is unchanged)

- [ ] 1.1 The start warning moves to `web/src/components/AutotuneStartNotice.jsx` and takes its limit from `AUTOTUNE_MAX_START_TEMP` in `web/src/utils/autotuneStart.js`; the eight catalogues carry the placeholder and render the same text as before

## 2. The check

- [ ] 2.1 `ApiService._onStatus` keeps `bd` as `status.boilerDiagnostics`, null when a telemetry frame has none; covered in `web/test/autotune-start.test.js`
- [ ] 2.2 `autotuneStartCheck` in `web/src/utils/autotuneStart.js` returns ready, hot, rising or unknown with the reading; `web/test/autotune-start.test.js` covers every scenario in the spec
- [ ] 2.3 `AutotuneStartNotice` shows the four notices and re-renders once a second; the three new messages are translated in all eight catalogues

## 3. Checks and bookkeeping

- [ ] 3.1 `FORK.md`: the entry under "What differs from upstream"
- [ ] 3.2 `npm run lint:check`, `node --test "test/*.test.js"`, `npm run build`; `openspec validate autotune-start-temp --strict`
- [ ] 3.3 Each notice rendered in a browser and captured for the report
