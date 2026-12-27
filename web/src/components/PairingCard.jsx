import Section from './Card.jsx';
import { isApp } from '../app/platform.js';
import { authState, forgetBrowser, showPairingDialog } from '../services/deviceAuth.js';

// Settings, System: whether this browser holds a key for the machine (spec client-pairing). English only, like
// the pairing dialog. The native app shell does not pair, so it shows nothing there.
export function PairingCard() {
  if (isApp) return null;
  const { client } = authState.value;
  return (
    <Section title='Pairing' className='h-full'>
      <p id='pairing-status' className='text-sm'>
        {client
          ? `This browser is paired with the machine as client ${client.cid}, “${client.name}”. It signs its requests, so it keeps working when the machine requires pairing.`
          : 'This browser is not paired. The machine answers it only while pairing is not required.'}
      </p>
      <p className='text-base-content/70 text-xs'>
        The key is kept in this browser’s storage for this address. Clients are listed and revoked,
        and the requirement is switched, on the machine’s touch screen: info screen, tap the QR
        code.
      </p>
      <div className='flex flex-col flex-wrap gap-4 sm:flex-row'>
        <button type='button' className='btn btn-outline btn-sm' onClick={showPairingDialog}>
          {client ? 'Pair again' : 'Pair this browser'}
        </button>
        {client && (
          <button type='button' className='btn btn-outline btn-sm' onClick={forgetBrowser}>
            Forget this browser’s key
          </button>
        )}
      </div>
    </Section>
  );
}
