import { useContext, useEffect, useState } from 'preact/hooks';
import { ApiServiceContext, machine } from '../../services/ApiService.js';
import { activeWarnings, parseWarningStates } from '../../utils/warnings.js';
import { BrewConfirmModal } from './BrewConfirmModal.jsx';

// Shows the brew confirmation whenever the controller asks for it, whichever UI or button started the brew.
// It closes when any UI answers: a cancel event, or the brew actually starting.
export function BrewConfirmHost() {
  const apiService = useContext(ApiServiceContext);
  const [warnings, setWarnings] = useState(null);
  const processActive = !!machine.value.status.process?.a;

  useEffect(() => {
    const confirmId = apiService.on('evt:brew:confirm', m =>
      setWarnings(activeWarnings(parseWarningStates(m.warn))),
    );
    const cancelId = apiService.on('evt:brew:confirm:cancel', () => setWarnings(null));
    return () => {
      apiService.off('evt:brew:confirm', confirmId);
      apiService.off('evt:brew:confirm:cancel', cancelId);
    };
  }, [apiService]);

  useEffect(() => {
    if (processActive) setWarnings(null);
  }, [processActive]);

  if (!warnings) return null;
  // Starts the display's flush, as the dashboard's button does. The stop ends a hold-to-flush and is ignored by a
  // fixed-length one; the release is caught on the window because this dialog is gone by then.
  const flush = held => {
    setWarnings(null);
    const stop = () => apiService.send({ tp: 'req:flush:stop' });
    apiService
      .request({ tp: 'req:flush:start' })
      .then(() => !held && stop())
      .catch(() => {});
    if (held) {
      const release = () => {
        window.removeEventListener('pointerup', release);
        window.removeEventListener('pointercancel', release);
        stop();
      };
      window.addEventListener('pointerup', release);
      window.addEventListener('pointercancel', release);
    }
  };
  return (
    <BrewConfirmModal
      warnings={warnings}
      onBack={() => {
        setWarnings(null);
        apiService.send({ tp: 'req:brew:confirm:cancel' });
      }}
      onFlush={warnings.some(w => w.key === 'flush') ? flush : undefined}
      onIgnore={() => {
        setWarnings(null);
        apiService.send({ tp: 'req:process:activate', ignoreWarnings: true });
      }}
    />
  );
}
