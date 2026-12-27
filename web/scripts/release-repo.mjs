import { readFileSync } from 'node:fs';

// The GitHub repository whose releases the firmware updates from is the GM_RELEASE_REPO build flag in
// platformio.ini (default in src/display/plugins/WebUIPlugin.h). The web UI reads the flag from the same
// file, so its release notes cannot name a different repository than the update check.
export const DEFAULT_RELEASE_REPO = 'jniebuhr/gaggimate';

const PLATFORMIO_INI = new URL('../../platformio.ini', import.meta.url);

// Matches -DGM_RELEASE_REPO=\"owner/name\" on a line that is not a comment.
const FLAG = /^[ \t]*-D[ \t]*GM_RELEASE_REPO=\\?"([\w.-]+\/[\w.-]+)\\?"/m;

export function releaseRepo(iniText) {
  return iniText.match(FLAG)?.[1] ?? DEFAULT_RELEASE_REPO;
}

export function readReleaseRepo() {
  return releaseRepo(readFileSync(PLATFORMIO_INI, 'utf8'));
}
