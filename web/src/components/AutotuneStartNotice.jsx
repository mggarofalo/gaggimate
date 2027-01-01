import { useEffect, useState } from 'preact/hooks';
import { Trans } from '@lingui/react/macro';
import { machine } from '../services/ApiService.js';
import { AUTOTUNE_MAX_START_TEMP, autotuneStartCheck } from '../utils/autotuneStart.js';

// What the Calibration tab says about the boiler before a PID autotune starts, and why the display did not start
// one (openspec/specs/autotune-start-check). `refused` is the reason from the display's answer to the last start,
// 'heating' or 'busy', or null.
export function AutotuneStartNotice({ refused = null }) {
  // Status frames re-render this through the signal. The timer does when they stop, so a stale reading is dropped.
  const [, setTick] = useState(0);
  useEffect(() => {
    const timer = setInterval(() => setTick(tick => tick + 1), 1000);
    return () => clearInterval(timer);
  }, []);

  const check = autotuneStartCheck(machine.value, Date.now());
  const limit = AUTOTUNE_MAX_START_TEMP;
  const temperature = check.temperature?.toFixed(1);
  // A refusal for heating has had its say once the boiler is no longer heating.
  const showRefusal = refused && (refused !== 'heating' || check.state === 'heating');

  return (
    <>
      {showRefusal && (
        <div className='alert alert-warning'>
          <div>
            <h3 className='font-bold'>
              <Trans>Autotune not started</Trans>
            </h3>
            <div className='text-sm'>
              {refused === 'heating' ? (
                <Trans>The boiler is heating.</Trans>
              ) : (
                <Trans>The machine is busy or not ready.</Trans>
              )}
            </div>
          </div>
        </div>
      )}
      {check.state === 'ready' ? (
        <div className='alert alert-success alert-soft text-base-content'>
          <span>
            <Trans>
              The boiler is at {temperature}°C and not heating up. The autotune process can start.
            </Trans>
          </span>
        </div>
      ) : (
        <div className='alert alert-warning'>
          <span>
            {check.state === 'hot' && (
              <Trans>
                The boiler is at {temperature}°C. Wait until it is below {limit}°C before starting
                the autotune process.
              </Trans>
            )}
            {check.state === 'heating' && (
              <Trans>
                The boiler is at {temperature}°C and heating, so an autotune cannot start. Switch
                the machine to standby and wait until this message changes.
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
      )}
    </>
  );
}
