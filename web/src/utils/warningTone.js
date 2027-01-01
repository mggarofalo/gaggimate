// How a pre-brew warning is drawn and whether a brew asks first. The firmware's rule
// (src/display/core/WarningPolicy.h), for the web UI: both must say the same of every kind and level.
// No imports, so `node --test` covers it: test/warning-tone.test.js.

// The level a warning is set to, as the firmware stores and sends it.
export const WARNING_LEVEL = { IGNORE: 0, WARN: 1, ERROR: 2 };

// What a warning is: something the machine found wrong or due, or something to do before the
// brew that it cannot check. A fact about the warning, in the table in warnings.js.
export const WARNING_KIND = { CONDITION: 'condition', REMINDER: 'reminder' };

export const WARNING_TONE = {
  HIDDEN: 'hidden',
  REMINDER: 'reminder',
  WARN: 'warn',
  ERROR: 'error',
};

// A warning with no kind is a condition, and one with no `active` is active (the confirm
// message lists only those).
export function warningTone({ kind, level, active = true }) {
  if (!active || (level !== WARNING_LEVEL.WARN && level !== WARNING_LEVEL.ERROR)) {
    return WARNING_TONE.HIDDEN;
  }
  if (kind === WARNING_KIND.REMINDER) return WARNING_TONE.REMINDER;
  return level === WARNING_LEVEL.ERROR ? WARNING_TONE.ERROR : WARNING_TONE.WARN;
}

// Whether a brew asks for confirmation first because of it.
export function warningAsks({ level, active = true }) {
  return active && level === WARNING_LEVEL.ERROR;
}

const TONE_CLASS = {
  [WARNING_TONE.HIDDEN]: 'hidden',
  [WARNING_TONE.REMINDER]: 'text-base-content',
  [WARNING_TONE.WARN]: 'text-warning',
  [WARNING_TONE.ERROR]: 'text-error',
};

// The text colour class its icon is drawn in.
export const warningToneClass = warning => TONE_CLASS[warningTone(warning)];
