// The start condition of a PID autotune, as the web UI checks it (openspec/specs/autotune-start-check).
// Kept free of Lingui and the DOM so it can be unit tested.

// The boiler should be below this before a test starts: °C as displayed, that is with the sensor offset subtracted.
// Upstream's figure. The controller stops a test as a thermal fault above 125 °C of its own reading
// (MAX_AUTOTUNE_TEMP in Heater.h), which is at most 80 °C here plus what the test adds, 10 to 25 °C.
export const AUTOTUNE_MAX_START_TEMP = 50;

// A telemetry frame older than this is no longer the boiler's temperature: six frames were missed.
const MAX_READING_AGE_MS = 3000;
// The trend compares the newest reading with one this much older. A rise of more than MAX_RISE over at least
// TREND_MIN_MS is 0.1 °C/s, the slope the test itself takes for the heater's effect (epsilon in Autotune.h).
// A test started on a rising boiler finds no reaction and heats at full power until it is stopped.
const TREND_MIN_MS = 10000;
const TREND_MAX_MS = 20000;
const MAX_RISE = 1;

// A telemetry frame's temperature is verified when the frame carries the controller's diagnostics with no fault
// flag, no trip reason and a raw temperature (0 means the last read failed). The display leaves the diagnostics
// out when they are stale or the controller sends none. A controller that has tripped keeps its trip reason until
// it restarts, also after its fault flags clear, and ignores a start.
const verified = entry =>
  Number.isFinite(entry?.currentTemperature) &&
  entry.boilerDiagnostics?.f === 0 &&
  entry.boilerDiagnostics.tr === 0 &&
  entry.boilerDiagnostics.rt > 0;

// What to tell the user before a test starts, from a machine state (ApiService's `connected` and `history`):
//   ready    below the limit and not rising
//   hot      at or above the limit
//   rising   below the limit and more than MAX_RISE above the reading TREND_MIN_MS to TREND_MAX_MS earlier
//   unknown  no verified reading, or none old enough to tell the trend
// `temperature` is the newest reading, absent when unknown. `now` is in ms, as Date.now().
export function autotuneStartCheck({ connected, history }, now) {
  const latest = history?.[history.length - 1];
  if (!connected || !verified(latest) || now - latest.timestamp > MAX_READING_AGE_MS)
    return { state: 'unknown' };
  const temperature = latest.currentTemperature;
  if (temperature >= AUTOTUNE_MAX_START_TEMP) return { state: 'hot', temperature };

  let earlier;
  for (let i = history.length - 2; i >= 0 && !earlier; i--)
    if (latest.timestamp - history[i].timestamp >= TREND_MIN_MS) earlier = history[i];
  if (!verified(earlier) || latest.timestamp - earlier.timestamp > TREND_MAX_MS)
    return { state: 'unknown' };
  const rising = temperature - earlier.currentTemperature > MAX_RISE;
  return { state: rising ? 'rising' : 'ready', temperature };
}
