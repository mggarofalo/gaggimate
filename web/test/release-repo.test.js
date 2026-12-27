import assert from 'node:assert/strict';
import test from 'node:test';
import { readReleaseRepo, releaseRepo } from '../scripts/release-repo.mjs';

test('reads the flag as platformio.ini writes it', () => {
  const ini = 'build_flags =\n    -DFOO=1\n    -DGM_RELEASE_REPO=\\"someone/gaggimate\\"\n';
  assert.equal(releaseRepo(ini), 'someone/gaggimate');
});

test('falls back to upstream without the flag', () => {
  assert.equal(releaseRepo('build_flags =\n    -DFOO=1\n'), 'jniebuhr/gaggimate');
});

test('ignores a commented-out flag', () => {
  assert.equal(
    releaseRepo('    ; -DGM_RELEASE_REPO=\\"someone/gaggimate\\"\n'),
    'jniebuhr/gaggimate',
  );
});

// Fork: a rebase that rewrites the flag's line must fail here, not ship release notes for upstream.
test("this fork's platformio.ini names the fork", () => {
  assert.equal(readReleaseRepo(), 'mggarofalo/gaggimate');
});
