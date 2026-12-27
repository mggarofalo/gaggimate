// Client pairing, the client's side of the scheme in openspec/specs/client-pairing/spec.md: pairing strings,
// the pairing proof, the derived key and the request token. No browser objects, so node --test checks it
// against test/client_auth_vectors.json, the same answers the firmware is held to. The firmware's side is
// src/display/core/ClientAuth.h and PairingCode.h.
import { hmacSha256 } from './sha256.js';

export const MAX_CLIENTS = 8;
export const MAX_NAME_BYTES = 24;
export const TOKEN_HEADER = 'X-GM-Auth';
export const TOKEN_PARAMETER = 'gm';

const BASE32 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ234567';
const CODE_BYTES = 16;
const CODE_CHARS = 26;

const encoder = new TextEncoder();
export const utf8 = text => encoder.encode(text);

export const toHex = bytes =>
  Array.from(bytes, byte => byte.toString(16).padStart(2, '0')).join('');

export function fromHex(hex) {
  const bytes = new Uint8Array(hex.length / 2);
  for (let i = 0; i < bytes.length; i++) bytes[i] = parseInt(hex.substr(i * 2, 2), 16);
  return bytes;
}

// The 16 code bytes from 26 base32 characters, in either case, ignoring dashes and spaces. Null when it is not
// exactly that, or when the two spare bits of the last character are set.
export function decodeCode(text) {
  const chars = text.replace(/[- ]/g, '').toUpperCase();
  if (chars.length !== CODE_CHARS) return null;
  const code = new Uint8Array(CODE_BYTES);
  let bits = 0;
  let held = 0;
  let written = 0;
  for (const char of chars) {
    const value = BASE32.indexOf(char);
    if (value < 0) return null;
    bits = (bits << 5) | value;
    held += 5;
    if (held >= 8 && written < CODE_BYTES) {
      held -= 8;
      code[written++] = (bits >> held) & 0xff;
    }
    bits &= (1 << held) - 1;
  }
  return bits === 0 ? code : null;
}

const SLOT = /^[1-9][0-9]*$/;

// Reads what the pairing panel shows: the typed form "<slot>-<CODE>", the QR code's address, or the address's
// fragment alone ("gm1.<slot>.<CODE>"). Null when it is none of them. One thing more than the firmware's own
// parser (pairing_code::parse) accepts: the typed form without its dash.
export function parsePairingString(text) {
  const body = text.slice(text.lastIndexOf('#') + 1);
  let slot;
  let rest;
  if (body.startsWith('gm1.')) {
    const dot = body.indexOf('.', 4);
    if (dot < 0) return null;
    slot = body.slice(4, dot);
    rest = body.slice(dot + 1);
  } else {
    // Typed with spaces only ("3 aaaqe ayeau ..."), the slot is the one character ahead of the code's 26.
    const compact = body.replace(/ /g, '');
    const dash = body.indexOf('-');
    if (dash < 0 && compact.length !== CODE_CHARS + 1) return null;
    slot = dash < 0 ? compact[0] : body.slice(0, dash).replace(/ /g, '');
    rest = dash < 0 ? compact.slice(1) : body.slice(dash + 1);
  }
  const cid = SLOT.test(slot) ? Number(slot) : 0;
  const code = decodeCode(rest);
  return cid >= 1 && cid <= MAX_CLIENTS && code ? { cid, code } : null;
}

// A client name the display accepts: 1 to 24 bytes of UTF-8 without control characters.
export function validName(name) {
  const length = utf8(name).length;
  // eslint-disable-next-line no-control-regex
  return length >= 1 && length <= MAX_NAME_BYTES && !/[\u0000-\u001f\u007f]/.test(name);
}

// "<Browser> on <Platform>", in ASCII because the display's fonts show nothing else.
export function deriveName(userAgent = '') {
  const pick = (table, fallback) =>
    table.find(([pattern]) => pattern.test(userAgent))?.[1] ?? fallback;
  const platform = pick(
    [
      [/iPhone/, 'iPhone'],
      [/iPad/, 'iPad'],
      [/Android/, 'Android'],
      [/Macintosh|Mac OS X/, 'Mac'],
      [/Windows/, 'Windows'],
      [/Linux|X11/, 'Linux'],
    ],
    'device',
  );
  // Order matters: Edge and Chrome both name Safari, and Edge names Chrome.
  const browser = pick(
    [
      [/Edg\//, 'Edge'],
      [/Firefox\/|FxiOS\//, 'Firefox'],
      [/Chrome\/|CriOS\//, 'Chrome'],
      [/Safari\//, 'Safari'],
    ],
    'Browser',
  );
  return `${browser} on ${platform}`;
}

const pairingMessage = (label, cid, cnHex) => `${label}\n${cid}\n${cnHex}`;

// Proves to the display that the client knows the code. `name` is last so that it cannot shift a field.
export const pairingProof = (code, cid, cnHex, name) =>
  toHex(hmacSha256(code, utf8(`${pairingMessage('gm1-pair', cid, cnHex)}\n${name}`)));

// The client's key, 32 bytes. The display derives the same one and the code is never used again.
export const deriveKey = (code, cid, cnHex) =>
  hmacSha256(code, utf8(pairingMessage('gm1-key', cid, cnHex)));

// The path the display signs: without the query, percent-escapes resolved and "+" read as a space.
export function signedPath(pathname) {
  const spaced = pathname.replace(/\+/g, ' ');
  try {
    return decodeURIComponent(spaced);
  } catch {
    return spaced;
  }
}

// Whether the display checks a token on this (decoded) path.
export const isProtected = path =>
  path === '/ws' || (path.startsWith('/api/') && path !== '/api/auth' && path !== '/api/pair');

// A counter the display has not seen from this client: the clock, or one past the last when the clock has not moved.
export const nextCounter = (nowMs, last) => Math.max(Math.floor(nowMs), last + 1);

// "v1.<cid>.<ctr>.<mac>" for one request. `method` in upper case; `path` as signedPath gives it.
export function requestToken({ key, boot, cid, ctr, method, path }) {
  const mac = hmacSha256(key, utf8(`gm1\n${boot}\n${cid}\n${ctr}\n${method}\n${path}`));
  return `v1.${cid}.${ctr}.${toHex(mac)}`;
}
