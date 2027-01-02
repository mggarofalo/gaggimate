// How the code of a page or tab is asked for again when it fails to load
// (openspec/specs/web-route-loading). No imports, so `node --test` covers it: test/chunk-retry.test.js.

// How long to wait before the second attempt and before the third. Short, because the notice
// that follows the last failure is of more use than a long silence.
export const RETRY_WAITS_MS = [1000, 3000];

const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));

// Calls `load` until it resolves: once, then once more after each wait. `beforeRetry` runs
// before each further call, and its failure counts as that attempt's. Rejects with the last
// error when every attempt has failed.
export async function loadWithRetry(
  load,
  { waits = RETRY_WAITS_MS, wait = sleep, beforeRetry } = {},
) {
  let lastError;
  for (let attempt = 0; attempt <= waits.length; attempt++) {
    try {
      if (attempt > 0) {
        await wait(waits[attempt - 1]);
        if (beforeRetry) await beforeRetry();
      }
      return await load();
    } catch (error) {
      lastError = error;
    }
  }
  throw lastError;
}
