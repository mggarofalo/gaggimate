import { useEffect, useState } from 'preact/hooks';
import { Trans } from '@lingui/react/macro';
import { machine } from '../services/ApiService.js';
import { AUTOTUNE_MAX_START_TEMP, autotuneStartCheck } from '../utils/autotuneStart.js';

// What the Calibration tab says about the boiler before a PID autotune starts (openspec/specs/autotune-start-check).
export function AutotuneStartNotice() {
  // Status frames re-render this through the signal. The timer does when they stop, so a stale reading is dropped.
  const [, setTick] = useState(0);
  useEffect(() => {
    const timer = setInterval(() => setTick(tick => tick + 1), 1000);
    return () => clearInterval(timer);
  }, []);

  const check = autotuneStartCheck(machine.value, Date.now());
  const limit = AUTOTUNE_MAX_START_TEMP;
  const temperature = check.temperature?.toFixed(1);

  if (check.state === 'ready') {
    return (
      <div className='alert alert-success alert-soft text-base-content'>
        <span>
          <Trans>
            The boiler is at {temperature}°C and not heating up. The autotune process can start.
          </Trans>
        </span>
      </div>
    );
  }
  return (
    <div className='alert alert-warning'>
      <span>
        {check.state === 'hot' && (
          <Trans>
            The boiler is at {temperature}°C. Wait until it is below {limit}°C before starting the
            autotune process.
          </Trans>
        )}
        {check.state === 'rising' && (
          <Trans>
            The boiler is at {temperature}°C and still heating up. Switch the machine to standby and
            wait until the temperature stops rising before starting the autotune process.
          </Trans>
        )}
        {check.state === 'unknown' && (
          <Trans>
            Please ensure the boiler temperature is below {limit}°C before starting the autotune
            process.
          </Trans>
        )}
      </span>
    </div>
  );
}
