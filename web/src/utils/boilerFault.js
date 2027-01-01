// What the web UI shows for a boiler fault (openspec/specs/uncommanded-heat): the controller's thermal trip, or the
// display finding the boiler heating with the heater commanded off. The words are the display's own
// (src/display/core/BoilerFault.h), the same as on the touch screen. Kept free of the DOM so it can be unit tested.

// The display's own error code, beside the controller's: the boiler heated with the heater commanded off.
export const UNCOMMANDED_HEAT = 100;

// The `uh` object of a fast status frame as ApiService keeps it; null when the alarm is not up.
export function parseUncommandedHeat(uh) {
  if (!uh || typeof uh !== 'object') return null;
  // `u`: it can be acknowledged only because the display has no reading of the boiler to check.
  return { canAcknowledge: !!uh.ack, waitSeconds: Number(uh.w) || 0, unread: !!uh.u };
}

// The `io` object of a fast status frame: the brew and steam switch inputs (null until the controller has reported
// them) and whether the display commands the brew valve open.
export function parseInputs(io) {
  const input = v => (v === 0 || v === 1 ? v === 1 : null);
  return { brewSwitch: input(io?.bs), steamSwitch: input(io?.ss), valveCommand: io?.v === 1 };
}

// The banner for a machine state (ApiService's `connected` and `status`), or null when there is nothing to show.
// A fault is one the display sends a title and instructions for; other errors keep the dashboard's one-line message.
// The system state is not asked: the display shows an update or an autotune before an error, and a fault is to be
// seen during those too.
export function boilerFaultView({ connected, status }) {
  const system = status?.system;
  if (!connected || !system?.faultTitle || !system.detail) return null;
  const alarm = system.code === UNCOMMANDED_HEAT ? (status.uncommandedHeat ?? null) : null;
  const temperature = Number.isFinite(status.currentTemperature) ? status.currentTemperature : null;
  return {
    title: system.faultTitle,
    detail: system.detail,
    temperature,
    acknowledgeable: system.code === UNCOMMANDED_HEAT,
    // Without the alarm's own state (its frame not in yet) nothing says the boiler is at rest.
    canAcknowledge: !!alarm?.canAcknowledge,
    waitSeconds: alarm?.waitSeconds ?? 0, // until it can be, once the boiler is at rest; 0 before that
    unread: !!alarm?.unread, // nothing was checked: the banner says so
  };
}

// What to say when the display refuses an acknowledgement, by the reason in its answer.
export function refusalText(reason) {
  if (reason === 'notAtRest')
    return 'Not acknowledged: the boiler has not been shown to have stopped heating yet.';
  if (reason === 'notLatched') return '';
  return 'The machine did not answer. Try again.';
}
