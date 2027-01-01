// Fork (spec image-rollback): what the System tab says about the firmware images, from the display's
// res:ota-settings frame. `displayImage` and `controllerImage` are 'confirmed', 'pending', 'rolled-back' or
// 'unknown'; `displayRevertReason` is there when the display reverted its own update at its deadline.
// English only, like the fork's other web text. No imports: web/test/image-state.test.js covers it.

// What a pending display image was still waiting for when it reverted itself (displayWaitingKey in
// lib/ImageRollback/src/ImageConfirmation.h).
const REVERT_REASONS = {
  startup: 'it did not finish starting',
  tasks: 'one of its tasks was not running',
  wifi: 'it did not get a Wi-Fi address',
  'update-check': 'it could not check for updates',
  controller: 'it did not connect to the controller',
  hold: 'it was not healthy for long enough',
};

const RESET_BEFORE_CONFIRMING = 'The new firmware restarted before it had confirmed itself.';

// Whether an update may be started. The display refuses one while its own image is pending.
export function updatesBlocked(status) {
  return status?.displayImage === 'pending';
}

// The notices to show, most urgent first: [{ key, level: 'warning' | 'info', text }].
export function updateNotices(status) {
  const notices = [];
  if (!status) return notices;
  if (status.displayImage === 'rolled-back') {
    const reason = REVERT_REASONS[status.displayRevertReason];
    const why = reason
      ? `The new firmware reverted itself because ${reason}.`
      : RESET_BEFORE_CONFIRMING;
    notices.push({
      key: 'display-rolled-back',
      level: 'warning',
      text: `The last display update was rolled back. ${why} The display is running ${runningVersion(status.displayVersion)}. You can try the update again.`,
    });
  }
  if (status.controllerImage === 'rolled-back') {
    notices.push({
      key: 'controller-rolled-back',
      level: 'warning',
      text: `The last controller update was rolled back. ${RESET_BEFORE_CONFIRMING} The controller is running ${runningVersion(status.controllerVersion)}. You can try the update again.`,
    });
  }
  if (updatesBlocked(status)) {
    notices.push({
      key: 'display-pending',
      level: 'info',
      text: 'The new display firmware is still checking itself, which takes a minute or two. Updates are available again once it has confirmed. If it has not within five minutes, the display restarts into the previous firmware.',
    });
  }
  return notices;
}

function runningVersion(version) {
  return version ? version : 'its previous firmware';
}
