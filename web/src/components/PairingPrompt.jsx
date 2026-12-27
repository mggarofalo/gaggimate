import { useEffect, useState } from 'preact/hooks';
import {
  authState,
  defaultClientName,
  forgetBrowser,
  hidePairingDialog,
  pairBrowser,
} from '../services/deviceAuth.js';

// The pairing dialog (spec client-pairing). It shows by itself when the machine refuses this browser, and when
// the owner opens it from Settings. English only: see the design notes of the web-ui-pairing change.

const HEADINGS = {
  unpaired: {
    title: 'This machine requires pairing',
    text: 'This browser has not been paired with the machine, so the machine does not answer it.',
  },
  refused: {
    title: 'The machine no longer accepts this browser',
    text: 'Its pairing was removed at the machine, or the machine was reset. Pair again to continue.',
  },
  replay: {
    title: 'The machine refused this browser’s requests',
    text: 'This usually means the clock of this device was set back. Pairing again, or restarting the machine, clears it.',
  },
  asked: {
    title: 'Pair this browser',
    text: 'A paired browser signs its requests, so it keeps working when the machine requires pairing.',
  },
};

const ERRORS = {
  incomplete:
    'That code is not complete. Type it as the machine shows it: a number, then 26 letters and digits.',
  name: 'The name must be 1 to 24 characters.',
  unreachable: 'The machine did not answer. Check that it is on, then try again.',
  rejected:
    'The machine did not accept that code. It may be mistyped, expired or already used. Tap Pair on the machine for a new one.',
  failed: 'The machine could not save the pairing. Try again.',
};

function errorText({ error, cid }) {
  if (error === 'storage') {
    return `The machine paired this browser as client ${cid}, but the browser could not store its key (private browsing does this). Revoke client ${cid} on the machine.`;
  }
  return ERRORS[error] ?? ERRORS.failed;
}

function heading({ status, reason }) {
  if (status === 'unpaired') return HEADINGS.unpaired;
  if (status === 'refused') return reason === 'replay' ? HEADINGS.replay : HEADINGS.refused;
  return HEADINGS.asked;
}

export function PairingPrompt() {
  const state = authState.value;
  const blocked = state.status === 'unpaired' || state.status === 'refused';
  const shown = blocked || state.dialog;
  const [code, setCode] = useState('');
  const [name, setName] = useState(defaultClientName);
  const [busy, setBusy] = useState(false);
  const [failure, setFailure] = useState(null);

  useEffect(() => {
    if (!shown) {
      setCode('');
      setFailure(null);
    }
  }, [shown]);

  if (!shown) return null;

  const { title, text } = heading(state);
  const error = failure ?? state.pairError;

  const onSubmit = async event => {
    event.preventDefault();
    setBusy(true);
    setFailure(null);
    const result = await pairBrowser(code, name.trim());
    // On success the page reloads; the dialog stays as it is until then.
    if (!result.ok) {
      setFailure(result);
      setBusy(false);
    }
  };

  return (
    <div
      className='fixed inset-0 z-50 flex items-center justify-center bg-black/60 p-4'
      role='dialog'
      aria-modal='true'
      aria-labelledby='pairing-title'
    >
      <div className='bg-base-100 text-base-content max-h-[90vh] w-full max-w-md overflow-y-auto rounded-lg p-6 shadow-xl'>
        <h3 id='pairing-title' className='mb-2 text-lg font-semibold'>
          {title}
        </h3>
        <p className='mb-3 text-sm'>{text}</p>
        <p className='text-base-content/70 mb-4 text-sm'>
          On the machine’s touch screen, open the info screen, tap the QR code, then tap Pair. Scan
          that QR code with this device’s camera, or type the code shown under it here. A code works
          once, for two minutes.
        </p>

        <form onSubmit={onSubmit} className='space-y-4'>
          <div>
            <label htmlFor='pairing-code' className='mb-1 block text-sm font-medium'>
              Code from the machine
            </label>
            <input
              id='pairing-code'
              name='pairing-code'
              type='text'
              className='input input-bordered w-full font-mono'
              placeholder='3-AAAQE-AYEAU-DAOCA-JBIFQ-YDIOB-4'
              value={code}
              onInput={e => setCode(e.target.value)}
              autoComplete='off'
              autoCapitalize='characters'
              autoCorrect='off'
              spellCheck={false}
              disabled={busy}
              required
            />
          </div>
          <div>
            <label htmlFor='pairing-name' className='mb-1 block text-sm font-medium'>
              Name shown on the machine
            </label>
            <input
              id='pairing-name'
              name='pairing-name'
              type='text'
              className='input input-bordered w-full'
              value={name}
              onInput={e => setName(e.target.value)}
              maxLength={24}
              autoComplete='off'
              disabled={busy}
              required
            />
          </div>

          {error && (
            <p id='pairing-error' className='text-error text-sm' role='alert'>
              {errorText(error)}
            </p>
          )}

          <div className='flex flex-wrap justify-end gap-2'>
            {state.status === 'refused' && (
              <button
                type='button'
                className='btn btn-ghost btn-sm'
                onClick={forgetBrowser}
                disabled={busy}
              >
                Forget this browser’s key
              </button>
            )}
            {!blocked && (
              <button
                type='button'
                className='btn btn-ghost btn-sm'
                onClick={hidePairingDialog}
                disabled={busy}
              >
                Cancel
              </button>
            )}
            <button type='submit' className='btn btn-primary btn-sm' disabled={busy}>
              {busy ? 'Pairing…' : 'Pair'}
            </button>
          </div>
        </form>
      </div>
    </div>
  );
}
