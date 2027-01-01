import assert from 'node:assert/strict';
import test from 'node:test';
import {
  confirmGroups,
  WARNING_KIND,
  WARNING_LEVEL,
  WARNING_TONE,
  warningAsks,
  warningTone,
  warningToneClass,
} from '../src/utils/warningTone.js';

const { CONDITION, REMINDER } = WARNING_KIND;
const { IGNORE, WARN, ERROR } = WARNING_LEVEL;

// The same table as test/test_warning_policy on the firmware.
test('a condition is drawn as upstream draws a warning: hidden, amber, red', () => {
  assert.equal(warningTone({ kind: CONDITION, level: IGNORE }), WARNING_TONE.HIDDEN);
  assert.equal(warningTone({ kind: CONDITION, level: WARN }), WARNING_TONE.WARN);
  assert.equal(warningTone({ kind: CONDITION, level: ERROR }), WARNING_TONE.ERROR);
});

test('a warning with no kind is a condition', () => {
  assert.equal(warningTone({ level: WARN }), WARNING_TONE.WARN);
  assert.equal(warningTone({ level: ERROR }), WARNING_TONE.ERROR);
});

test('a reminder is never drawn as a fault, whatever its level', () => {
  assert.equal(warningTone({ kind: REMINDER, level: IGNORE }), WARNING_TONE.HIDDEN);
  assert.equal(warningTone({ kind: REMINDER, level: WARN }), WARNING_TONE.REMINDER);
  assert.equal(warningTone({ kind: REMINDER, level: ERROR }), WARNING_TONE.REMINDER);
});

test('what is not active is hidden and asks nothing', () => {
  for (const kind of [CONDITION, REMINDER]) {
    for (const level of [IGNORE, WARN, ERROR]) {
      assert.equal(warningTone({ kind, level, active: false }), WARNING_TONE.HIDDEN);
      assert.equal(warningAsks({ kind, level, active: false }), false);
    }
  }
});

test('a level that is none of the three hides', () => {
  for (const level of [-1, 3, 255, undefined, '2']) {
    assert.equal(warningTone({ kind: CONDITION, level }), WARNING_TONE.HIDDEN);
    assert.equal(warningTone({ kind: REMINDER, level }), WARNING_TONE.HIDDEN);
    assert.equal(warningAsks({ level }), false);
  }
});

test('the top level asks, for a condition and for a reminder alike', () => {
  for (const kind of [CONDITION, REMINDER]) {
    assert.equal(warningAsks({ kind, level: IGNORE }), false);
    assert.equal(warningAsks({ kind, level: WARN }), false);
    assert.equal(warningAsks({ kind, level: ERROR }), true);
  }
});

test('the levels are the numbers the firmware stores', () => {
  assert.deepEqual(WARNING_LEVEL, { IGNORE: 0, WARN: 1, ERROR: 2 });
});

test('each tone has its colour, and a reminder the text colour', () => {
  assert.equal(warningToneClass({ level: WARN }), 'text-warning');
  assert.equal(warningToneClass({ level: ERROR }), 'text-error');
  assert.equal(warningToneClass({ kind: REMINDER, level: ERROR }), 'text-base-content');
  assert.equal(warningToneClass({ kind: REMINDER, level: WARN }), 'text-base-content');
});

// The confirm message lists what is shown, with no `active`.
const valve = { key: 'steamValve', kind: REMINDER, level: ERROR };
const battery = { key: 'scaleBattery', level: ERROR };
const temperature = { key: 'temperature', level: WARN };

test('the confirm dialog lists reminders apart from warnings', () => {
  const groups = confirmGroups([temperature, valve, battery]);
  assert.deepEqual(groups.reminders, [valve]);
  assert.deepEqual(groups.conditions, [temperature, battery]);
});

test('a reminder that asks is not an error in the dialog', () => {
  assert.equal(confirmGroups([valve]).hasError, false);
  assert.equal(confirmGroups([valve, temperature]).hasError, false);
});

test('an error-level warning is, with or without a reminder beside it', () => {
  assert.equal(confirmGroups([battery]).hasError, true);
  assert.equal(confirmGroups([valve, battery]).hasError, true);
  assert.deepEqual(confirmGroups([battery]).reminders, []);
});
