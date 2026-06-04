#!/usr/bin/env python3
"""Decode Matrix-1000 masters SysEx (cmd 03 03) and explain 351 vs 355-byte frames."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path
from typing import List, Optional, Tuple

# Oberheim master map (bytes 0..171); see docs/M1000_MASTERS_SYSEX.md (M1000; not Matrix-6).
MASTER_NAMES = {
    0: "reserved",
    1: "vibrato_speed",
    2: "vibrato_speed_mod_src",
    3: "vibrato_speed_mod_amt",
    4: "vibrato_waveform",
    5: "vibrato_amplitude",
    6: "vibrato_amp_mod_src",
    7: "vibrato_amp_mod_amt",
    8: "master_tune_signed6",
    9: "unused",
    10: "unused",
    11: "midi_channel",
    12: "midi_omni",
    13: "midi_controllers",
    14: "midi_patch_change",
    15: "unused",
    16: "unused",
    17: "pedal1_cc",
    18: "pedal2_cc",
    19: "lever2_cc",
    20: "lever3_cc",
    21: "pedal2_invert",
    22: "levers_invert",
    23: "display_brightness",
    24: "squick_enable",
    25: "patch_map_echo",
    26: "stereo_output",
    27: "unused",
    28: "pressure_standoff",
    29: "spillover_enable",
    30: "unused",
    31: "midi_active_sensing",
    32: "midi_echo",
    33: "patch_map_enable",
    34: "master_transpose_signed6",
    35: "midi_mono_mode",
    164: "bend_range",
    165: "bank_lock",
    166: "group_num_units",
    167: "group_unit_number",
    168: "group_mode_enable_msb",
    169: "unison_enable",
    170: "volume_invert",
    171: "memory_protect",
    172: "wire_ext_172",
    173: "wire_ext_173",
}


def decode_bend_wire_byte(raw: int) -> int:
    """Decode M1000 wire byte 164 to semitones 1–24.

    Some units pad one nibble with 0xF (e.g. 0x2F → 2).
    0xFF (blank EEPROM or both nibbles 0xF) → default 2.
    """
    bend_min, bend_default, bend_max = 1, 2, 24
    if bend_min <= raw <= bend_max:
        return raw
    low = raw & 0x0F
    high = (raw >> 4) & 0x0F
    if low == 0x0F and high == 0x0F:
        return bend_default
    low_valid = bend_min <= low <= bend_max
    high_valid = bend_min <= high <= bend_max
    if low == 0x0F and high_valid:
        return high
    if high == 0x0F and low_valid:
        return low
    if high_valid and not low_valid:
        return high
    if low_valid and not high_valid:
        return low
    if low_valid and high_valid:
        return min(low, high)
    return bend_default


def parse_hex_blob(text: str) -> bytes:
    tokens = re.findall(r"[0-9A-Fa-f]{1,2}", text)
    return bytes(int(token, 16) for token in tokens)


def load_frame(path: Path) -> bytes:
    raw = path.read_bytes()
    if raw and raw[0] == 0xF0:
        return raw
    text = path.read_text(errors="replace")
    return parse_hex_blob(text)


def unpack_masters(sysex: bytes) -> Tuple[int, int, List[int], int, bool]:
    if len(sysex) < 7 or sysex[-1] != 0xF7:
        raise ValueError("frame must start with F0 and end with F7")
    hdr = 1 if sysex[0] == 0xF0 else 0
    if sysex[hdr : hdr + 4] != bytes([0x10, 0x06, 0x03, 0x03]):
        raise ValueError("expected header 10 06 03 03 after F0")
    data_start = hdr + 4
    chk_index = len(sysex) - 2
    if chk_index <= data_start or ((chk_index - data_start) & 1) != 0:
        raise ValueError("invalid data/checksum layout")
    packed_count = (chk_index - data_start) // 2
    packed: List[int] = []
    for index in range(packed_count):
        low = sysex[data_start + 2 * index] & 0x0F
        high = sysex[data_start + 2 * index + 1] & 0x0F
        packed.append((high << 4) | low)
    checksum = sum(packed) & 0x7F
    chk_rx = sysex[chk_index]
    return hdr, data_start, packed, chk_rx, checksum == chk_rx


def describe_frame(sysex: bytes, verbose: bool) -> None:
    hdr, _data_start, packed, chk_rx, chk_ok = unpack_masters(sysex)
    wire_len = len(sysex)
    packed_count = len(packed)
    print(f"wire_bytes={wire_len} packed_bytes={packed_count} header_index={hdr}")
    print(f"expected: 351/172 (Oberheim) or 355/174 (extended)")
    print(f"checksum rx={chk_rx} calc={sum(packed) & 0x7F} {'OK' if chk_ok else 'MISMATCH'}")
    if not chk_ok:
        return

    if packed_count == 172:
        print("variant: stock Oberheim / Gligli 1.16 ROM (LDX #172 in firmware dump loops)")
    elif packed_count == 174:
        print("variant: extended dump (+2 bytes before checksum; Ctrlr stores bytes 0..171 only)")
        print(f"  byte 172 ({MASTER_NAMES[172]}): {packed[172]}  (not in Oberheim map)")
        print(f"  byte 173 ({MASTER_NAMES[173]}): {packed[173]}  (not in Oberheim map)")
    else:
        print(f"variant: non-standard packed length {packed_count}")

    print("\nTail (official map bytes 160..171):")
    for index in range(160, min(172, packed_count)):
        name = MASTER_NAMES.get(index, f"byte_{index}")
        value = packed[index]
        extra = ""
        if index == 164:
            extra = f"  decoded={decode_bend_wire_byte(value)}"
        print(f"  [{index:3d}] {name:24s} = {value}{extra}")

    if verbose:
        print("\nFull map (bytes with names):")
        for index, value in enumerate(packed):
            name = MASTER_NAMES.get(index)
            if name or index < 36 or index >= 160:
                label = name or f"byte_{index}"
                print(f"  [{index:3d}] {label:28s} = {value}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "input",
        nargs="?",
        type=Path,
        help="SysEx file (.syx / binary) or omit for chaosmatrix factory hex",
    )
    parser.add_argument("-v", "--verbose", action="store_true", help="print full named map")
    args = parser.parse_args()

    if args.input:
        sysex = load_frame(args.input)
    else:
        # Factory capture in chaosmatrix.ino (verified 351 bytes / 172 packed).
        hex_dump = """
        F0 10 06 03 03 00 00 08 02 00 00 00 00 00 00 00
        00 01 00 0F 03 00 00 00 00 0F 03 00 00 01 00 01
        00 01 00 01 00 00 00 04 00 00 04 01 00 02 00 00
        00 00 00 0B 01 00 00 00 00 00 00 01 00 05 00 00
        00 00 00 01 00 00 00 00 00 00 00 00 00 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
        0F 0F 0F 0F 0F 0F 0F 0F 0F 00 00 00 00 02 00 00
        00 01 00 00 00 00 00 00 00 00 00 00 00 19 F7
        """
        sysex = parse_hex_blob(hex_dump)

    try:
        describe_frame(sysex, args.verbose)
    except ValueError as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
