// Shown where a page or a Settings tab would be, when its code could not be loaded after every
// attempt (openspec/specs/web-route-loading). English only, as the fork's other notices are
// (PairingPrompt, BoilerFaultBanner).
export function RouteLoadError() {
  return (
    <div
      id='route-load-error'
      className='alert alert-error alert-vertical sm:alert-horizontal'
      role='alert'
    >
      <div>
        <h3 className='font-bold'>This page could not be loaded</h3>
        <p className='text-sm'>
          The machine did not send all of the page. Check that it is on and on the network, then
          reload.
        </p>
      </div>
      <button type='button' className='btn btn-sm' onClick={() => window.location.reload()}>
        Reload
      </button>
    </div>
  );
}
