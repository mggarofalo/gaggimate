import { useContext, useEffect, useState } from 'preact/hooks';
import { ApiServiceContext, machine } from '../services/ApiService.js';
import { boilerFaultView, refusalText } from '../utils/boilerFault.js';

// The banner for a boiler fault, on every page (openspec/specs/uncommanded-heat). The title and the instructions are
// the display's own words, so the browser and the touch screen say the same. English only, as the display is.
// The display's own finding is acknowledged here too: on a display without a screen this is the only place.

const CONFIRM_MS = 4000; // how long "Confirm" waits for the second click

export function BoilerFaultBanner() {
  const apiService = useContext(ApiServiceContext);
  const [confirming, setConfirming] = useState(false);
  const [refused, setRefused] = useState('');
  const view = boilerFaultView(machine.value);
  const ready = !!view?.canAcknowledge;

  useEffect(() => {
    if (!confirming) return undefined;
    const timer = setTimeout(() => setConfirming(false), CONFIRM_MS);
    return () => clearTimeout(timer);
  }, [confirming]);
  useEffect(() => {
    if (!ready) setConfirming(false);
  }, [ready]);

  if (!view) return null;

  const onAcknowledge = async () => {
    if (!confirming) {
      setRefused('');
      setConfirming(true); // the first click only arms the button
      return;
    }
    setConfirming(false);
    try {
      const answer = await apiService.request({ tp: 'req:boiler-fault:ack' });
      setRefused(answer.success ? '' : refusalText(answer.reason));
    } catch {
      setRefused(refusalText());
    }
  };

  return (
    <div
      className='alert alert-error fixed top-2 left-1/2 z-50 w-[min(42rem,calc(100vw-1rem))] -translate-x-1/2 shadow-lg'
      role='alert'
    >
      <div className='w-full'>
        <h3 className='text-lg font-bold'>{view.title}</h3>
        <p className='text-sm'>{view.detail}</p>
        {view.temperature !== null && (
          <p className='mt-2 font-semibold'>Boiler {view.temperature.toFixed(0)} °C</p>
        )}
        {view.acknowledgeable && (
          <div className='mt-2 flex flex-wrap items-center gap-3'>
            <button
              type='button'
              className={`btn btn-sm ${confirming ? 'btn-warning' : ''}`}
              disabled={!ready}
              onClick={onAcknowledge}
            >
              {confirming ? 'Confirm: allow heating again' : 'Acknowledge'}
            </button>
            {!ready && (
              <span className='text-sm'>
                Checking that the boiler has stopped heating
                {view.waitSeconds > 0 ? `: ${view.waitSeconds} s` : ''}
              </span>
            )}
            {ready && view.unread && (
              <span className='text-sm'>
                The boiler cannot be checked. Acknowledge only if it has cooled.
              </span>
            )}
          </div>
        )}
        {refused && <p className='mt-2 text-sm'>{refused}</p>}
      </div>
    </div>
  );
}
