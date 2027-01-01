#!/usr/bin/env python3
"""Bench tool for docs/ota-rollback-bench.md: reads and stages the boot-selection sector ("otadata").

Both boards keep it at 0xe000, 0x2000 bytes: two 4 KiB sectors, each holding one entry that says which app slot to
boot and what state its image is in. The bootloader prints nothing, so a dump of this sector is how the bench sees
what it did.

    ota_bench_otadata.py show  otadata.bin
        Prints both entries and which slot the bootloader will boot next.

    ota_bench_otadata.py stage otadata.bin staged.bin
        Writes a copy in which the slot that is NOT running is marked "new", as the firmware's own update code
        leaves it after writing an image there. Flash the image to that slot and staged.bin to 0xe000: the
        bootloader then boots it once as pending. This is the shortcut delivery; the firmware's update path is not
        exercised.

Reads and writes files only; it never touches a serial port.
"""
import binascii
import struct
import sys

SECTOR = 0x1000
ENTRY = struct.Struct("<I20sII")  # ota_seq, seq_label, ota_state, crc (esp_ota_select_entry_t)
BLANK = 0xFFFFFFFF
STATES = {
    0x0: "new (an update wrote it; not booted yet)",
    0x1: "pending (booted once; reverts at the next reset unless the firmware confirms it)",
    0x2: "valid (confirmed)",
    0x3: "invalid (the firmware reverted it)",
    0x4: "aborted (reset while pending; the bootloader reverted it)",
    BLANK: "undefined (flashed over USB, or never set)",
}
NEW, PENDING, INVALID, ABORTED = 0x0, 0x1, 0x3, 0x4


def crc_of(seq):
    # esp_rom_crc32_le(UINT32_MAX, &ota_seq, 4)
    return binascii.crc32(struct.pack("<I", seq), 0xFFFFFFFF) & 0xFFFFFFFF


def entries(data):
    if len(data) != 2 * SECTOR:
        sys.exit(f"expected {2 * SECTOR} bytes (read_flash 0xe000 0x2000), got {len(data)}")
    result = []
    for sector in range(2):
        seq, _, state, crc = ENTRY.unpack_from(data, sector * SECTOR)
        # USB flashing writes sequence 0 to the second sector (boot_app0.bin): it names no slot.
        written = seq not in (0, BLANK)
        intact = written and crc == crc_of(seq)
        # What the bootloader will boot: a written entry with a good checksum whose image was not given up on. An
        # entry still pending is given up on at the next boot, and every dump is followed by one.
        bootable = intact and state not in (PENDING, INVALID, ABORTED)
        result.append({"sector": sector, "seq": seq, "state": state, "written": written, "intact": intact,
                       "bootable": bootable, "slot": (seq - 1) % 2 if written else None})
    return result


def active(found):
    bootable = [e for e in found if e["bootable"]]
    return max(bootable, key=lambda e: e["seq"]) if bootable else None


def describe(entry):
    if not entry["written"]:
        return f"sector {entry['sector']}: empty"
    state = STATES.get(entry["state"], f"unknown state {entry['state']:#x}")
    checksum = "" if entry["intact"] else "  ** bad checksum: ignored by the bootloader **"
    return f"sector {entry['sector']}: sequence {entry['seq']}, slot app{entry['slot']}, {state}{checksum}"


def show(path):
    found = entries(open(path, "rb").read())
    for entry in found:
        print(describe(entry))
    current = active(found)
    if current is None:
        print("boots next: app0 (no usable entry)")
    else:
        print(f"boots next: app{current['slot']}")


def stage(path, out_path):
    data = bytearray(open(path, "rb").read())
    found = entries(data)
    current = active(found)
    if current is None:
        # Nothing usable: app0 runs. Mark app1 new in the first sector.
        sector, seq = 0, 2
    else:
        sector, seq = 1 - current["sector"], current["seq"] + 1
    entry = ENTRY.pack(seq, b"\xff" * 20, NEW, crc_of(seq))
    data[sector * SECTOR:(sector + 1) * SECTOR] = entry + b"\xff" * (SECTOR - len(entry))
    open(out_path, "wb").write(data)
    slot = (seq - 1) % 2
    running = "app0" if current is None else f"app{current['slot']}"
    print(f"running slot: {running}")
    print(f"staged: app{slot} marked new (sequence {seq}) in sector {sector}")
    print(f"flash the image to app{slot} and {out_path} to 0xe000 (slot offsets are in docs/ota-rollback-bench.md)")


def main(argv):
    if len(argv) == 3 and argv[1] == "show":
        show(argv[2])
    elif len(argv) == 4 and argv[1] == "stage":
        stage(argv[2], argv[3])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
