// What the web UI says about the boiler before a PID autotune starts (openspec/specs/autotune-start-check).
// Kept free of Lingui and the DOM so it can be unit tested.

// The boiler should be below this before a test starts: °C as displayed, that is with the sensor offset subtracted.
// Upstream's figure, and advice only: the display refuses a start while the boiler is heating, not when it is hot.
// The controller stops a test as a thermal fault above 125 °C of its own reading (MAX_AUTOTUNE_TEMP in Heater.h),
// which is at most 80 °C here plus what the test adds, 10 to 25 °C.
export const AUTOTUNE_MAX_START_TEMP = 50;

// A telemetry frame older than this is no longer the boiler's temperature: six frames were missed.
const MAX_READING_AGE_MS = 3000;

// What to tell the user before a test starts, from a machine state (ApiService's `connected` and `history`):
//   ready    not heating and below the limit
//   hot      not heating and at or above the limit
//   heating  the display says the boiler is heating; it refuses a start
//   unknown  no fresh telemetry frame, or the display cannot tell
// Whether the boiler is heating is the display's verdict (`ats` in the status frame; the rule is in
// src/display/core/AutotuneStart.h). `temperature` is the newest reading, absent when unknown. `now` is in ms, as
// Date.now().
export function autotuneStartCheck({ connected, history }, now) {
  const latest = history?.[history.length - 1];
  const fresh = connected && latest && now - latest.timestamp <= MAX_READING_AGE_MS;
  const verdict = latest?.autotuneStart;
  if (!fresh || !Number.isFinite(latest.currentTemperature)) return { state: 'unknown' };
  if (verdict !== 'heating' && verdict !== 'steady') return { state: 'unknown' };
  const temperature = latest.currentTemperature;
  if (verdict === 'heating') return { state: 'heating', temperature };
  return { state: temperature >= AUTOTUNE_MAX_START_TEMP ? 'hot' : 'ready', temperature };
}
