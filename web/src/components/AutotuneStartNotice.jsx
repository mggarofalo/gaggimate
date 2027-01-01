import { Trans } from '@lingui/react/macro';
import { AUTOTUNE_MAX_START_TEMP } from '../utils/autotuneStart.js';

// What the Calibration tab says about the boiler before a PID autotune starts (openspec/specs/autotune-start-check).
export function AutotuneStartNotice() {
  const limit = AUTOTUNE_MAX_START_TEMP;
  return (
    <div className='alert alert-warning'>
      <span>
        <Trans>
          Please ensure the boiler temperature is below {limit}°C before starting the autotune
          process.
        </Trans>
      </span>
    </div>
  );
}
