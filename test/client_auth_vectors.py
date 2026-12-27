#!/usr/bin/env python3
"""Writes test/client_auth_vectors.json: known answers for client pairing and request tokens.

Every implementation of the scheme (the firmware's native suites, the simulator script, and later the
web UI, the bridge and a native app) checks itself against that file. The answers come from Python's
own hmac and base64, not from the firmware's code. Run it again after changing a case:

    python3 test/client_auth_vectors.py

The scheme is specified in openspec/specs/client-pairing/spec.md.
"""

import base64
import hashlib
import hmac
import json
import pathlib

HOST = "192.168.1.50"  # stands in for the device address in the QR code's URL
WINDOW = 16


def mac(key: bytes, text: str) -> bytes:
    return hmac.new(key, text.encode("utf-8"), hashlib.sha256).digest()


def case(label, code_hex, cid, cn_hex, name, boot, ctr, method, path, target=None):
    code = bytes.fromhex(code_hex)
    b32 = base64.b32encode(code).decode().rstrip("=")
    groups = "-".join(b32[i : i + 5] for i in range(0, len(b32), 5))
    key = mac(code, f"gm1-key\n{cid}\n{cn_hex}")
    request_mac = mac(key, f"gm1\n{boot}\n{cid}\n{ctr}\n{method}\n{path}").hex()
    return {
        "label": label,
        # What the client puts on the request line, when that is not the path it signs.
        **({"request_target": target} if target else {}),
        "code_hex": code_hex,
        "code": b32,
        "cid": cid,
        "typed": f"{cid}-{groups}",
        "url": f"http://{HOST}/#gm1.{cid}.{b32}",
        "cn_hex": cn_hex,
        "name": name,
        "proof": mac(code, f"gm1-pair\n{cid}\n{cn_hex}\n{name}").hex(),
        "key_hex": key.hex(),
        "boot": boot,
        "ctr": ctr,
        "method": method,
        "path": path,
        "mac": request_mac,
        "token": f"v1.{cid}.{ctr}.{request_mac}",
    }


CASES = [
    case("the worked example in the design", "000102030405060708090a0b0c0d0e0f", 3, "101112131415161718191a1b1c1d1e1f",
         "bridge", "0123456789abcdef", 1798377815000, "GET", "/api/history/index.bin"),
    case("WebSocket upgrade", "ffeeddccbbaa99887766554433221100", 1, "00000000000000000000000000000000",
         "Kitchen iPad", "ffffffffffffffff", 1, "GET", "/ws"),
    case("largest slot and largest counter", "a1b2c3d4e5f60718293a4b5c6d7e8f90", 8, "0f1e2d3c4b5a69788796a5b4c3d2e1f0",
         "x", "0000000000000000", 2**53 - 1, "POST", "/api/settings"),
    case("name in UTF-8, 24 bytes", "5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a", 5, "deadbeefdeadbeefdeadbeefdeadbeef",
         "Küche – Telefon 1 ☕", "9f8e7d6c5b4a3921", 1798377815001, "DELETE", "/api/profiles/image"),
    case("path with a decoded space", "00000000000000000000000000000000", 2, "ffffffffffffffffffffffffffffffff",
         "a name with spaces", "00000000000000ff", 42, "GET", "/api/history/my shot.slog"),
    # The server reads "+" in a path as a space, as it does "%20": the client signs what the server will see.
    case("a plus sign on the request line is a space to the server", "0f0e0d0c0b0a09080706050403020100", 4,
         "00112233445566778899aabbccddeeff", "plus", "1122334455667788", 7, "GET", "/api/history/a b.slog",
         target="/api/history/a+b.slog"),
]
assert CASES[3]["name"].encode("utf-8").__len__() == 24
# The design's worked example, computed there independently.
assert CASES[0]["code"] == "AAAQEAYEAUDAOCAJBIFQYDIOB4"
assert CASES[0]["proof"] == "62bde59e0b973d88ca658120b71f9ee25e8e3da103145d9e877e7f7655e8ff3d"
assert CASES[0]["key_hex"] == "9e9fa51aa3dccef0c8024bb17ac671d819d5d4379bee7c83e4bc1e4e6efd1032"
assert CASES[0]["mac"] == "d206e4c198ea50ee811839e70d6af4d267403555726e0004423baafe7162bdce"

M = "d206e4c198ea50ee811839e70d6af4d267403555726e0004423baafe7162bdce"
BAD_TOKENS = [
    {"token": "", "why": "empty"},
    {"token": f"v1.3.1", "why": "three parts"},
    {"token": f"v1.3.1.{M}.x", "why": "five parts"},
    {"token": f"v2.3.1.{M}", "why": "unknown version"},
    {"token": f"V1.3.1.{M}", "why": "version in upper case"},
    {"token": f"v1.0.1.{M}", "why": "slot 0"},
    {"token": f"v1.9.1.{M}", "why": "slot 9"},
    {"token": f"v1.03.1.{M}", "why": "slot with a leading zero"},
    {"token": f"v1..1.{M}", "why": "empty slot"},
    {"token": f"v1.3.0.{M}", "why": "counter 0"},
    {"token": f"v1.3.01.{M}", "why": "counter with a leading zero"},
    {"token": f"v1.3.{2**53}.{M}", "why": "counter above 2^53 - 1"},
    {"token": f"v1.3.99999999999999999999.{M}", "why": "counter that overflows 64 bits"},
    {"token": f"v1.3.-1.{M}", "why": "negative counter"},
    {"token": f"v1.3.1e3.{M}", "why": "counter that is not digits"},
    {"token": f"v1.3..{M}", "why": "empty counter"},
    {"token": f"v1.3.1.{M[:-1]}", "why": "MAC one character short"},
    {"token": f"v1.3.1.{M}0", "why": "MAC one character long"},
    {"token": f"v1.3.1.{M.upper()}", "why": "MAC in upper case"},
    {"token": f"v1.3.1.{'g' * 64}", "why": "MAC that is not hex"},
    {"token": f" v1.3.1.{M}", "why": "leading space"},
    {"token": f"v1.3.1.{M}\n", "why": "trailing line feed"},
]

# What a client may be given to type or scan, and what it means.
CODE = CASES[0]["code"]
GOOD_PAIRING_STRINGS = [
    {"text": CASES[0]["typed"], "cid": 3, "code_hex": CASES[0]["code_hex"], "why": "as shown on the screen"},
    {"text": CASES[0]["url"], "cid": 3, "code_hex": CASES[0]["code_hex"], "why": "the QR code's URL"},
    {"text": f"gm1.3.{CODE}", "cid": 3, "code_hex": CASES[0]["code_hex"], "why": "the URL's fragment alone"},
    {"text": f"3-{CODE}", "cid": 3, "code_hex": CASES[0]["code_hex"], "why": "typed without grouping"},
    {"text": f"3-{CODE.lower()}", "cid": 3, "code_hex": CASES[0]["code_hex"], "why": "typed in lower case"},
    {"text": " 3 - aaaqe ayeau daoca jbifq ydiob 4 ", "cid": 3, "code_hex": CASES[0]["code_hex"], "why": "typed with spaces"},
    {"text": CASES[2]["typed"], "cid": 8, "code_hex": CASES[2]["code_hex"], "why": "slot 8"},
]
BAD_PAIRING_STRINGS = [
    {"text": "", "why": "empty"},
    {"text": CODE, "why": "no slot"},
    {"text": f"0-{CODE}", "why": "slot 0"},
    {"text": f"9-{CODE}", "why": "slot 9"},
    {"text": f"3-{CODE[:-1]}", "why": "25 characters"},
    {"text": f"3-{CODE}A", "why": "27 characters"},
    {"text": f"3-{CODE[:-1]}5", "why": "last character with spare bits set"},
    {"text": f"3-{CODE[:-1]}1", "why": "1 is not in the base32 alphabet"},
    {"text": f"3-{CODE[:-2]}0O", "why": "0 is not in the base32 alphabet"},
    {"text": f"gm2.3.{CODE}", "why": "unknown version"},
    {"text": f"http://{HOST}/#gm1.3", "why": "fragment without a code"},
]

PATHS = [
    {"path": "/ws", "protected": True},
    {"path": "/api/settings", "protected": True},
    {"path": "/api/status", "protected": True},
    {"path": "/api/history/index.bin", "protected": True},
    {"path": "/api/history/000042.slog", "protected": True},
    {"path": "/api/core-dump", "protected": True},
    {"path": "/api/profiles/image", "protected": True},
    {"path": "/api/", "protected": True},
    {"path": "/api/auth/", "protected": True},
    {"path": "/api/pair/x", "protected": True},
    {"path": "/api/authx", "protected": True},
    {"path": "/api/auth", "protected": False},
    {"path": "/api/pair", "protected": False},
    {"path": "/", "protected": False},
    {"path": "/index.html", "protected": False},
    {"path": "/assets/app.js", "protected": False},
    {"path": "/settings", "protected": False},
    {"path": "/api", "protected": False},
    {"path": "/ws/", "protected": False},
    {"path": "/wsx", "protected": False},
    {"path": "/API/settings", "protected": False},
    {"path": "//api/settings", "protected": False},
    {"path": "/generate_204", "protected": False},
    {"path": "", "protected": False},
]


def check_replay(steps):
    """The rule, written out once more here so the expectations below are checked, not assumed."""
    seen = [0] * WINDOW
    for step in steps:
        if step.get("repair"):
            seen = [0] * WINDOW
            continue
        ctr = step["ctr"]
        ok = ctr not in seen and ctr > min(seen)
        if ok:
            seen[seen.index(min(seen))] = ctr
        assert ok == step["accept"], (ctr, step)
    return steps


def accept(*ctrs):
    return [{"ctr": c, "accept": True} for c in ctrs]


def refuse(*ctrs):
    return [{"ctr": c, "accept": False} for c in ctrs]


REPLAY = [
    {"label": "in order", "steps": check_replay(accept(1, 2, 3, 1798377815000, 1798377815001))},
    {"label": "out of order within the window", "steps": check_replay(accept(100, 110, 105, 101, 109, 102))},
    {"label": "a duplicate", "steps": check_replay(accept(7, 8) + refuse(7, 8) + accept(9) + refuse(9))},
    {
        "label": "older than the window",
        # 17 accepted counters push 100 out; 100 and anything below the smallest kept are then refused.
        "steps": check_replay(accept(*range(100, 117)) + refuse(100, 99, 1) + accept(117) + refuse(101)),
    },
    {
        "label": "a late counter is accepted only while it is above the smallest of the 16",
        # 15 counters leave one empty place, which 150 takes; from then on 150 is the smallest kept.
        "steps": check_replay(accept(*range(200, 215)) + accept(150) + refuse(150, 149) + accept(215) + refuse(151)),
    },
    {
        "label": "a fresh window after pairing again",
        "steps": check_replay(accept(5000, 5001) + refuse(5000) + [{"repair": True}] + accept(1, 5000)),
    },
]

out = {
    "about": "Known answers for GaggiMate client pairing and request tokens. Generated by test/client_auth_vectors.py; "
    "do not edit by hand. Scheme: openspec/specs/client-pairing/spec.md.",
    "version": 1,
    "window": WINDOW,
    "cases": CASES,
    "bad_tokens": BAD_TOKENS,
    "good_pairing_strings": GOOD_PAIRING_STRINGS,
    "bad_pairing_strings": BAD_PAIRING_STRINGS,
    "paths": PATHS,
    "replay": REPLAY,
}
target = pathlib.Path(__file__).with_name("client_auth_vectors.json")
target.write_text(json.dumps(out, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
print(f"wrote {target} ({len(CASES)} cases)")
