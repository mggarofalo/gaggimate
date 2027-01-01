// The start condition of a PID autotune, as the web UI checks it (openspec/specs/autotune-start-check).
// Kept free of Lingui and the DOM so it can be unit tested.

// The boiler should be below this before a test starts: °C as displayed, that is with the sensor offset subtracted.
// Upstream's figure. The controller stops a test as a thermal fault above 125 °C of its own reading
// (MAX_AUTOTUNE_TEMP in Heater.h), which is at most 80 °C here plus what the test adds, 10 to 25 °C.
export const AUTOTUNE_MAX_START_TEMP = 50;
