import assert from 'node:assert/strict';
import { registerHooks } from 'node:module';
import test, { mock } from 'node:test';
import { AUTOTUNE_MAX_START_TEMP, autotuneStartCheck } from '../src/utils/autotuneStart.js';

// openspec/specs/autotune-start-check

const NOW = 1_800_000_000_000;
const OK = { rt: 31.5, sp: 0, on: 0, f: 0, tr: 0, pk: 0 };

// One telemetry frame as ApiService keeps it in `history`, `secondsAgo` before NOW.
const reading = (secondsAgo, currentTemperature, boilerDiagnostics = OK) => ({
  timestamp: new Date(NOW - secondsAgo * 1000),
  currentTemperature,
  boilerDiagnostics,
});

// A frame every 500 ms from `seconds` ago until NOW; `temperatureAt(secondsAgo)` gives each reading.
const frames = (seconds, temperatureAt, boilerDiagnostics = OK) => {
  const history = [];
  for (let ago = seconds; ago >= 0; ago -= 0.5)
    history.push(reading(ago, temperatureAt(ago), boilerDiagnostics));
  return history;
};

const check = (history, { connected = true, now = NOW } = {}) =>
  autotuneStartCheck({ connected, history }, now);

test('the limit is 50 °C as displayed', () => {
  assert.equal(AUTOTUNE_MAX_START_TEMP, 50);
});

test('cold and at rest: ready, with the reading', () => {
  assert.deepEqual(check(frames(30, () => 23.5)), { state: 'ready', temperature: 23.5 });
});

test('sensor noise of a quarter of a degree either way is not a rise', () => {
  const history = frames(30, ago => 23.5 + (ago % 1 ? 0.25 : -0.25));
  assert.equal(check(history).state, 'ready');
});

test('too hot: hot, with the reading', () => {
  assert.deepEqual(check(frames(30, () => 93)), { state: 'hot', temperature: 93 });
});

test('exactly at the limit is too hot, just under it is not', () => {
  assert.equal(check(frames(30, () => 50)).state, 'hot');
  assert.equal(check(frames(30, () => 49.9)).state, 'ready');
});

test('heating up from cold: rising', () => {
  // 0.8 °C/s: 38 °C now, 30 °C ten seconds ago
  assert.deepEqual(check(frames(30, ago => 38 - 0.8 * ago)), { state: 'rising', temperature: 38 });
});

test('a rise of exactly 1 °C in 10 s is not rising, a little more is', () => {
  assert.equal(check([reading(10, 30), reading(0, 31)]).state, 'ready');
  assert.equal(check([reading(10, 30), reading(0, 31.1)]).state, 'rising');
});

test('the heater went off a few seconds ago: still rising', () => {
  // rose 6 °C between 14 s and 8 s ago, flat since
  const history = frames(30, ago => (ago > 14 ? 30 : ago > 8 ? 30 + (14 - ago) : 36));
  assert.equal(check(history).state, 'rising');
});

test('cooling down: ready', () => {
  assert.equal(check(frames(30, ago => 45 + 0.1 * ago)).state, 'ready');
});

test('hot and rising: hot', () => {
  assert.equal(check(frames(30, ago => 80 - ago)).state, 'hot');
});

test('not connected: unknown', () => {
  assert.deepEqual(
    check(
      frames(30, () => 23.5),
      { connected: false },
    ),
    { state: 'unknown' },
  );
});

test('no frames yet: unknown', () => {
  assert.equal(check([]).state, 'unknown');
  assert.equal(autotuneStartCheck({ connected: true }, NOW).state, 'unknown');
});

test('newest frame without diagnostics (controller link down, stale, stock controller): unknown', () => {
  const history = [...frames(30, () => 23.5).slice(0, -1), reading(0, 23.5, null)];
  assert.equal(check(history).state, 'unknown');
});

test('a fault flag, a held trip reason or a raw temperature of 0: unknown', () => {
  for (const faulty of [
    { ...OK, f: 1 },
    { ...OK, f: 2 },
    { ...OK, f: 4 },
    { ...OK, tr: 3 }, // an aborted autotune: no fault flag, and the controller ignores a start until it restarts
    { ...OK, tr: 2 },
    { ...OK, rt: 0 },
  ]) {
    const history = [...frames(30, () => 23.5).slice(0, -1), reading(0, 23.5, faulty)];
    assert.equal(check(history).state, 'unknown', JSON.stringify(faulty));
  }
});

test('a temperature that is not a number: unknown', () => {
  for (const value of [NaN, null, undefined, '23.5'])
    assert.equal(check([...frames(30, () => 23.5), reading(0, value)]).state, 'unknown');
});

test('frames stopped arriving: unknown once the newest is more than 3 s old', () => {
  const history = frames(30, () => 23.5);
  assert.equal(check(history, { now: NOW + 3000 }).state, 'ready');
  assert.equal(check(history, { now: NOW + 3001 }).state, 'unknown');
});

test('page just loaded: unknown until a reading 10 s older exists', () => {
  assert.equal(check(frames(4, () => 23.5)).state, 'unknown');
  assert.equal(check(frames(9.5, () => 23.5)).state, 'unknown');
  assert.equal(check(frames(10, () => 23.5)).state, 'ready');
});

test('a hot boiler needs no earlier reading', () => {
  assert.deepEqual(check([reading(0, 93)]), { state: 'hot', temperature: 93 });
});

test('the earlier reading must be verified too', () => {
  const history = [reading(10, -8, { ...OK, f: 2, rt: 0 }), reading(0, 23.5)];
  assert.equal(check(history).state, 'unknown');
});

test('a gap of more than 20 s before the newest frames: unknown until 10 s have arrived again', () => {
  const old = [reading(60, 23.5), reading(25, 23.5)];
  assert.equal(check([...old, ...frames(5, () => 23.5)]).state, 'unknown');
  assert.equal(check([...old, ...frames(10, () => 23.5)]).state, 'ready');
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
  const frame = message =>
    api._onMessage({ data: JSON.stringify({ tp: 'evt:status', ...message }) });
  const state = () => autotuneStartCheck(api.state.value, Date.now()).state;
  const bd = { rt: 31.5, sp: 0, on: 0, f: 0, tr: 0, pk: 0 };

  for (let i = 0; i < 20; i++) {
    frame({ ct: 23.5, bd });
    mock.timers.tick(500);
  }
  frame({ ct: 23.5, bd });
  assert.equal(api.state.value.status.boilerDiagnostics.rt, 31.5);
  assert.equal(state(), 'ready');

  // A state-only frame (no `ct`) says nothing about the boiler and leaves the diagnostics alone.
  frame({ m: 0 });
  assert.equal(api.state.value.status.boilerDiagnostics.rt, 31.5);
  assert.equal(state(), 'ready');

  // A telemetry frame without `bd`: the display had no fresh diagnostics.
  mock.timers.tick(500);
  frame({ ct: 23.5 });
  assert.equal(api.state.value.status.boilerDiagnostics, null);
  assert.equal(state(), 'unknown');

  mock.timers.reset();
});
