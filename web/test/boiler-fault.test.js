import assert from 'node:assert/strict';
import test from 'node:test';
import {
  UNCOMMANDED_HEAT,
  boilerFaultView,
  parseInputs,
  parseUncommandedHeat,
  refusalText,
} from '../src/utils/boilerFault.js';

// openspec/specs/uncommanded-heat

const system = (code, detail = 'Do this.', faultTitle = 'A title', state = 'error') => ({
  state,
  message: state === 'error' ? faultTitle : 'Updating...',
  code,
  faultTitle,
  detail,
});
const view = (status, connected = true) => boilerFaultView({ connected, status });

test('no banner when the machine is ready, not connected or has nothing to say', () => {
  assert.equal(
    view({ system: { state: 'ready', message: '', code: 0, faultTitle: '', detail: '' } }),
    null,
  );
  assert.equal(view({}), null);
  assert.equal(view({ system: system(4) }, false), null);
  assert.equal(view({ system: system(2, '') }), null); // an error the display has no instructions for
});

test('the thermal trip: the display’s words and the temperature, nothing to acknowledge', () => {
  assert.deepEqual(
    view({ system: system(4, 'Unplug.', 'Boiler over temperature'), currentTemperature: 171.4 }),
    {
      title: 'Boiler over temperature',
      detail: 'Unplug.',
      temperature: 171.4,
      acknowledgeable: false,
      canAcknowledge: false,
      waitSeconds: 0,
      unread: false,
    },
  );
});

test('a fault is shown whatever the system state: during an update or an autotune too', () => {
  // The display shows an update or an autotune before an error, so `state` and `message` are about that. The
  // fault's own title and detail are sent all the while.
  for (const state of ['updating', 'autotuning']) {
    const v = view({
      system: system(UNCOMMANDED_HEAT, 'Do this.', 'Heater is not obeying', state),
      uncommandedHeat: parseUncommandedHeat({ ack: 0, w: 0 }),
    });
    assert.equal(v.title, 'Heater is not obeying');
    assert.equal(v.detail, 'Do this.');
    assert.equal(v.acknowledgeable, true);
  }
  const trip = view({ system: system(4, 'Unplug.', 'Boiler over temperature', 'updating') });
  assert.equal(trip.title, 'Boiler over temperature');
  assert.equal(trip.acknowledgeable, false);
});

test('the display’s own alarm while the boiler is not at rest: acknowledgeable, but not now', () => {
  const v = view({
    system: system(UNCOMMANDED_HEAT),
    uncommandedHeat: parseUncommandedHeat({ ack: 0, w: 0 }),
    currentTemperature: 120,
  });
  assert.equal(v.acknowledgeable, true);
  assert.equal(v.canAcknowledge, false);
  assert.equal(v.waitSeconds, 0);
});

test('at rest but not for long enough: the wait is shown', () => {
  const v = view({
    system: system(UNCOMMANDED_HEAT),
    uncommandedHeat: parseUncommandedHeat({ ack: 0, w: 17 }),
  });
  assert.equal(v.canAcknowledge, false);
  assert.equal(v.waitSeconds, 17);
  assert.equal(v.temperature, null);
});

test('at rest for long enough: it can be acknowledged', () => {
  const v = view({
    system: system(UNCOMMANDED_HEAT),
    uncommandedHeat: parseUncommandedHeat({ ack: 1, w: 0 }),
  });
  assert.equal(v.canAcknowledge, true);
});

test('a boiler the display cannot read: acknowledgeable, and marked as not checked', () => {
  const v = view({
    system: system(UNCOMMANDED_HEAT),
    uncommandedHeat: parseUncommandedHeat({ ack: 1, w: 0, u: 1 }),
  });
  assert.equal(v.canAcknowledge, true);
  assert.equal(v.unread, true);
  const checked = view({
    system: system(UNCOMMANDED_HEAT),
    uncommandedHeat: parseUncommandedHeat({ ack: 1, w: 0, u: 0 }),
  });
  assert.equal(checked.unread, false);
});

test('the alarm’s state not in yet: not acknowledgeable now', () => {
  const v = view({ system: system(UNCOMMANDED_HEAT) });
  assert.equal(v.acknowledgeable, true);
  assert.equal(v.canAcknowledge, false);
});

test('the alarm’s state is ignored for the controller’s trip', () => {
  const v = view({ system: system(4), uncommandedHeat: parseUncommandedHeat({ ack: 1 }) });
  assert.equal(v.acknowledgeable, false);
  assert.equal(v.canAcknowledge, false);
});

test('the uh object: absent means the alarm is not up', () => {
  assert.equal(parseUncommandedHeat(undefined), null);
  assert.equal(parseUncommandedHeat(null), null);
  assert.deepEqual(parseUncommandedHeat({ ack: 0, w: 12 }), {
    canAcknowledge: false,
    waitSeconds: 12,
    unread: false,
  });
});

test('the io object: a switch the controller has not reported is null', () => {
  assert.deepEqual(parseInputs({ bs: null, ss: 1, v: 0 }), {
    brewSwitch: null,
    steamSwitch: true,
    valveCommand: false,
  });
  assert.deepEqual(parseInputs({ bs: 0, ss: 0, v: 1 }), {
    brewSwitch: false,
    steamSwitch: false,
    valveCommand: true,
  });
  assert.deepEqual(parseInputs(undefined), {
    brewSwitch: null,
    steamSwitch: null,
    valveCommand: false,
  });
});

test('a refusal says why', () => {
  assert.match(refusalText('notAtRest'), /not been shown to have stopped heating/);
  assert.equal(refusalText('notLatched'), '');
  assert.match(refusalText(undefined), /did not answer/);
});
