import assert from 'node:assert/strict';
import test from 'node:test';

import { RETRY_WAITS_MS, loadWithRetry } from '../src/utils/chunkRetry.js';

// A loader that fails `failures` times, then resolves; and a record of what was waited for.
function scripted(failures) {
  const log = [];
  let calls = 0;
  return {
    log,
    calls: () => calls,
    load: async () => {
      calls += 1;
      log.push('load');
      if (calls <= failures) throw new Error(`attempt ${calls} failed`);
      return `loaded on attempt ${calls}`;
    },
    wait: async ms => log.push(`wait ${ms}`),
    beforeRetry: async () => log.push('before'),
  };
}

test('the waits are 1 s, then 3 s', () => {
  assert.deepEqual(RETRY_WAITS_MS, [1000, 3000]);
});

test('a loader that works is called once, with no wait', async () => {
  const s = scripted(0);
  assert.equal(await loadWithRetry(s.load, s), 'loaded on attempt 1');
  assert.deepEqual(s.log, ['load']);
});

test('a loader that fails once is called again after the first wait', async () => {
  const s = scripted(1);
  assert.equal(await loadWithRetry(s.load, s), 'loaded on attempt 2');
  assert.deepEqual(s.log, ['load', 'wait 1000', 'before', 'load']);
});

test('a loader that fails twice is called a third time after the second wait', async () => {
  const s = scripted(2);
  assert.equal(await loadWithRetry(s.load, s), 'loaded on attempt 3');
  assert.deepEqual(s.log, ['load', 'wait 1000', 'before', 'load', 'wait 3000', 'before', 'load']);
});

test('a loader that always fails is called three times and the last error is given', async () => {
  const s = scripted(Infinity);
  await assert.rejects(loadWithRetry(s.load, s), /attempt 3 failed/);
  assert.equal(s.calls(), 3);
});

test('a failure in what runs before a further attempt counts as that attempt', async () => {
  const s = scripted(1);
  let prepared = 0;
  const beforeRetry = async () => {
    prepared += 1;
    if (prepared === 1) throw new Error('stylesheet failed');
  };
  assert.equal(await loadWithRetry(s.load, { ...s, beforeRetry }), 'loaded on attempt 2');
  assert.deepEqual(s.log, ['load', 'wait 1000', 'wait 3000', 'load']);
});

test('when the last attempt fails before the loader runs, that error is given', async () => {
  const s = scripted(Infinity);
  const beforeRetry = async () => {
    throw new Error('stylesheet failed');
  };
  await assert.rejects(loadWithRetry(s.load, { ...s, beforeRetry }), /stylesheet failed/);
  assert.equal(s.calls(), 1);
});

test('the waits can be given', async () => {
  const s = scripted(3);
  assert.equal(await loadWithRetry(s.load, { ...s, waits: [5, 6, 7] }), 'loaded on attempt 4');
  assert.deepEqual(
    s.log.filter(entry => entry.startsWith('wait')),
    ['wait 5', 'wait 6', 'wait 7'],
  );
});
