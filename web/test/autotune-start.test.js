import assert from 'node:assert/strict';
import { registerHooks } from 'node:module';
import test, { mock } from 'node:test';
import { AUTOTUNE_MAX_START_TEMP, autotuneStartCheck } from '../src/utils/autotuneStart.js';

// openspec/specs/autotune-start-check

const NOW = 1_800_000_000_000;

// The newest telemetry frame as ApiService keeps it in `history`, `secondsAgo` before NOW.
const frame = (currentTemperature, autotuneStart, secondsAgo = 0) => ({
  timestamp: new Date(NOW - secondsAgo * 1000),
  currentTemperature,
  autotuneStart,
});

const check = (history, { connected = true, now = NOW } = {}) =>
  autotuneStartCheck({ connected, history }, now);

test('the limit is 50 °C as displayed', () => {
  assert.equal(AUTOTUNE_MAX_START_TEMP, 50);
});

test('steady and cold: ready, with the reading', () => {
  assert.deepEqual(check([frame(23.5, 'steady')]), { state: 'ready', temperature: 23.5 });
});

test('steady and hot: hot, with the reading', () => {
  assert.deepEqual(check([frame(93, 'steady')]), { state: 'hot', temperature: 93 });
});

test('exactly at the limit is too hot, just under it is not', () => {
  assert.equal(check([frame(50, 'steady')]).state, 'hot');
  assert.equal(check([frame(49.9, 'steady')]).state, 'ready');
});

test('the display says heating: heating, at any temperature', () => {
  assert.deepEqual(check([frame(38, 'heating')]), { state: 'heating', temperature: 38 });
  assert.deepEqual(check([frame(93, 'heating')]), { state: 'heating', temperature: 93 });
});

test('only the newest frame counts', () => {
  assert.equal(check([frame(30, 'heating', 1), frame(30.2, 'steady')]).state, 'ready');
  assert.equal(check([frame(30, 'steady', 1), frame(30.2, 'heating')]).state, 'heating');
});

test('the display cannot tell: unknown', () => {
  assert.deepEqual(check([frame(23.5, 'unknown')]), { state: 'unknown' });
});

test('no verdict in the frame (older display firmware), or one this page does not know: unknown', () => {
  for (const verdict of [null, undefined, '', 'ready', 0, true])
    assert.equal(check([frame(23.5, verdict)]).state, 'unknown', String(verdict));
});

test('not connected: unknown', () => {
  assert.deepEqual(check([frame(23.5, 'steady')], { connected: false }), { state: 'unknown' });
  assert.equal(check([frame(38, 'heating')], { connected: false }).state, 'unknown');
});

test('no frames yet: unknown', () => {
  assert.equal(check([]).state, 'unknown');
  assert.equal(autotuneStartCheck({ connected: true }, NOW).state, 'unknown');
});

test('a temperature that is not a number: unknown', () => {
  for (const value of [NaN, null, undefined, '23.5'])
    assert.equal(check([frame(value, 'steady')]).state, 'unknown');
});

test('frames stopped arriving: unknown once the newest is more than 3 s old', () => {
  assert.equal(check([frame(23.5, 'steady')], { now: NOW + 3000 }).state, 'ready');
  assert.equal(check([frame(23.5, 'steady')], { now: NOW + 3001 }).state, 'unknown');
  assert.equal(check([frame(38, 'heating')], { now: NOW + 3001 }).state, 'unknown');
});

// ApiService's Vite-only imports are stubbed for plain Node, as in api-service-reconnect.test.js.
const stubs = {
  '/utils/warnings.js': 'export const parseWarningStates = () => ({});',
  '/app/platform.js': "export const isApp = false; export const nativePlatform = () => 'web';",
  '/app/machines.js': 'export const machineSocketUrl = () => null;',
};
registerHooks({
  resolve(specifier, context, next) {
    const stub = Object.keys(stubs).find(suffix => specifier.endsWith(suffix));
    if (stub)
      return { url: `data:text/javascript,${encodeURIComponent(stubs[stub])}`, shortCircuit: true };
    return next(specifier, context);
  },
});
const { default: ApiService, createMachineState } = await import('../src/services/ApiService.js');

test('status frames from the display give the check what it needs', () => {
  mock.timers.enable({ apis: ['Date', 'setTimeout'], now: NOW });
  const api = new ApiService({ socketUrl: 'ws://machine/ws', state: createMachineState() });
  const send = message =>
    api._onMessage({ data: JSON.stringify({ tp: 'evt:status', ...message }) });
  const state = () => autotuneStartCheck(api.state.value, Date.now()).state;

  // The page needs no history of its own: the first frame is enough.
  send({ ct: 23.5, ats: 'steady' });
  assert.equal(api.state.value.status.autotuneStart, 'steady');
  assert.equal(state(), 'ready');

  mock.timers.tick(500);
  send({ ct: 24.1, ats: 'heating' });
  assert.equal(state(), 'heating');

  // A state-only frame (no `ct`) says nothing about the boiler and leaves the verdict alone.
  send({ m: 1 });
  assert.equal(api.state.value.status.autotuneStart, 'heating');
  assert.equal(state(), 'heating');

  mock.timers.tick(500);
  send({ ct: 93, ats: 'steady' });
  assert.equal(state(), 'hot');

  // A telemetry frame without `ats`: a display that does not send its verdict.
  mock.timers.tick(500);
  send({ ct: 23.5 });
  assert.equal(api.state.value.status.autotuneStart, null);
  assert.equal(state(), 'unknown');

  mock.timers.reset();
});
