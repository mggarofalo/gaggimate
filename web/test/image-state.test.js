import assert from 'node:assert/strict';
import test from 'node:test';
import { updateNotices, updatesBlocked } from '../src/utils/imageState.js';

const versions = { displayVersion: 'v1.10.0-fork6', controllerVersion: 'v1.10.0-fork6' };

test('nothing to report for confirmed or unknown images', () => {
  assert.deepEqual(
    updateNotices({ ...versions, displayImage: 'confirmed', controllerImage: 'confirmed' }),
    [],
  );
  assert.deepEqual(
    updateNotices({ ...versions, displayImage: 'confirmed', controllerImage: 'unknown' }),
    [],
  );
});

test('a frame from firmware without the fields reports nothing and blocks nothing', () => {
  assert.deepEqual(updateNotices(versions), []);
  assert.deepEqual(updateNotices(undefined), []);
  assert.equal(updatesBlocked(versions), false);
  assert.equal(updatesBlocked(undefined), false);
});

test('a display update the display reverted itself names the reason and the running version', () => {
  const notices = updateNotices({
    ...versions,
    displayImage: 'rolled-back',
    displayRevertReason: 'update-check',
    controllerImage: 'confirmed',
  });
  assert.equal(notices.length, 1);
  assert.equal(notices[0].key, 'display-rolled-back');
  assert.equal(notices[0].level, 'warning');
  assert.match(notices[0].text, /display update was rolled back/);
  assert.match(notices[0].text, /because it could not check for updates/);
  assert.match(notices[0].text, /running v1\.10\.0-fork6/);
});

test('every reason the display can store has its own words', () => {
  const seen = new Set();
  for (const reason of ['startup', 'tasks', 'wifi', 'update-check', 'controller', 'hold']) {
    const [notice] = updateNotices({
      ...versions,
      displayImage: 'rolled-back',
      displayRevertReason: reason,
    });
    assert.match(notice.text, /reverted itself because /, reason);
    seen.add(notice.text);
  }
  assert.equal(seen.size, 6);
});

test('a display update reverted by a reset, or for a reason this build does not know, says it restarted', () => {
  for (const status of [
    { ...versions, displayImage: 'rolled-back' },
    { ...versions, displayImage: 'rolled-back', displayRevertReason: 'something-new' },
  ]) {
    const [notice] = updateNotices(status);
    assert.match(notice.text, /restarted before it had confirmed itself/);
    assert.doesNotMatch(notice.text, /because/);
  }
});

test('a controller rollback names the controller and its version', () => {
  const notices = updateNotices({
    displayVersion: 'v1.10.0-fork7',
    controllerVersion: 'v1.10.0-fork6',
    displayImage: 'confirmed',
    controllerImage: 'rolled-back',
  });
  assert.equal(notices.length, 1);
  assert.equal(notices[0].key, 'controller-rolled-back');
  assert.match(notices[0].text, /controller update was rolled back/);
  assert.match(notices[0].text, /controller is running v1\.10\.0-fork6/);
});

test('both boards rolled back gives both notices, the display first', () => {
  const notices = updateNotices({
    ...versions,
    displayImage: 'rolled-back',
    controllerImage: 'rolled-back',
  });
  assert.deepEqual(
    notices.map(n => n.key),
    ['display-rolled-back', 'controller-rolled-back'],
  );
});

test('a pending display says so and blocks updates; a pending controller does neither', () => {
  const pendingDisplay = { ...versions, displayImage: 'pending', controllerImage: 'confirmed' };
  assert.equal(updatesBlocked(pendingDisplay), true);
  const notices = updateNotices(pendingDisplay);
  assert.equal(notices.length, 1);
  assert.equal(notices[0].key, 'display-pending');
  assert.equal(notices[0].level, 'info');

  // The controller's state is as it booted; it is not sent again when it confirms, so it is not shown.
  const pendingController = { ...versions, displayImage: 'confirmed', controllerImage: 'pending' };
  assert.equal(updatesBlocked(pendingController), false);
  assert.deepEqual(updateNotices(pendingController), []);
});

test('a missing version still reads as a sentence', () => {
  const [notice] = updateNotices({ displayImage: 'rolled-back' });
  assert.match(notice.text, /running its previous firmware/);
});
