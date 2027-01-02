import lazy from 'preact-iso/lazy';
import { loadWithRetry } from './chunkRetry.js';
import { RouteLoadError } from '../components/RouteLoadError.jsx';

// The stylesheets whose request failed. A browser still gives such a link a `sheet` (Chrome 159
// and WebKit 27 both do), so the only sign is its `error` event, which does not bubble but
// reaches a capturing listener on the document.
const failedStylesheets = new Set();
document.addEventListener(
  'error',
  event => {
    const link = event.target;
    if (link instanceof HTMLLinkElement && link.rel === 'stylesheet') failedStylesheets.add(link);
  },
  true,
);

// Vite's loader asks for a chunk's stylesheet once and never again, loaded or not (`preloadOnce`
// in its preload helper), so importing the chunk again would show the page without it. Each
// failed link is replaced by a copy, which makes the browser ask again.
function reloadFailedStylesheets() {
  const failed = [...failedStylesheets].filter(link => link.isConnected);
  failedStylesheets.clear();
  return Promise.all(
    failed.map(
      link =>
        new Promise((resolve, reject) => {
          const copy = link.cloneNode();
          copy.addEventListener('load', resolve);
          copy.addEventListener('error', () => reject(new Error(`Unable to load ${link.href}`)));
          link.replaceWith(copy);
        }),
    ),
  );
}

// preact-iso's `lazy` for a page or tab, which asks for its code once and keeps the result,
// failed or not: one lost transfer left the page area empty until a reload. Here the code is
// asked for again (chunkRetry.js), and when that fails too the page is a notice with a Reload
// button (openspec/specs/web-route-loading).
export default function lazyRoute(load) {
  return lazy(() =>
    loadWithRetry(load, { beforeRetry: reloadFailedStylesheets }).catch(error => {
      console.error('A page could not be loaded:', error);
      return RouteLoadError;
    }),
  );
}
