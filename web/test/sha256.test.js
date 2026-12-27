import assert from 'node:assert/strict';
import { createHash, createHmac, randomBytes } from 'node:crypto';
import test from 'node:test';
import { hmacSha256, sha256 } from '../src/services/sha256.js';

const hex = bytes => Buffer.from(bytes).toString('hex');
const ascii = text => new TextEncoder().encode(text);

test('SHA-256 of the FIPS 180-4 examples', () => {
  assert.equal(
    hex(sha256(ascii(''))),
    'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855',
  );
  assert.equal(
    hex(sha256(ascii('abc'))),
    'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad',
  );
  assert.equal(
    hex(sha256(ascii('abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq'))),
    '248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1',
  );
});

test('HMAC-SHA256 of the RFC 4231 test cases 1, 2 and 6', () => {
  assert.equal(
    hex(hmacSha256(new Uint8Array(20).fill(0x0b), ascii('Hi There'))),
    'b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7',
  );
  assert.equal(
    hex(hmacSha256(ascii('Jefe'), ascii('what do ya want for nothing?'))),
    '5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843',
  );
  // A key longer than one block is hashed first.
  assert.equal(
    hex(
      hmacSha256(
        new Uint8Array(131).fill(0xaa),
        ascii('Test Using Larger Than Block-Size Key - Hash Key First'),
      ),
    ),
    '60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54',
  );
});

test('agrees with Node for every length around the block boundaries', () => {
  for (let length = 0; length <= 200; length++) {
    const message = randomBytes(length);
    assert.equal(hex(sha256(message)), createHash('sha256').update(message).digest('hex'));
    const key = randomBytes(length);
    assert.equal(
      hex(hmacSha256(key, message)),
      createHmac('sha256', key).update(message).digest('hex'),
    );
  }
});

test('agrees with Node for a message of several kilobytes', () => {
  const message = randomBytes(10000);
  assert.equal(hex(sha256(message)), createHash('sha256').update(message).digest('hex'));
});
