#!/usr/bin/env python3
"""Verify PatchFactory_BANKn against SysEx and PatchNames_ROM."""

from __future__ import annotations

import argparse
import csv
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))

from matrix_sysex_codec import (  # noqa: E402
    VOICE_BYTES,
    decode_patch_name,
    load_voice_dumps_from_syx,
    names_match,
    parse_factory_bank,
    parse_patch_names_rom,
    require_voice_bank,
)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bank", type=int, required=True, help="Matrix ROM bank 2-9")
    parser.add_argument("--syx", type=Path, help="Golden SysEx for this bank")
    parser.add_argument(
        "--factory-ino",
        type=Path,
        default=ROOT / "factory_patch.ino",
    )
    parser.add_argument("--csv-out", type=Path, help="Optional CSV diff snippet")
    args = parser.parse_args()

    if args.bank < 2 or args.bank > 9:
        print("error: --bank must be 2..9", file=sys.stderr)
        return 1

    exit_code = 0
    factory_text = args.factory_ino.read_text()
    try:
        factory_rows = parse_factory_bank(factory_text, args.bank)
    except ValueError as error:
        print(f"error: {error}", file=sys.stderr)
        return 1

    rom_names = parse_patch_names_rom(factory_text)[args.bank]
    row_count = len(factory_rows)

    print(f"PatchFactory_BANK{args.bank}: {row_count} rows in firmware")
    name_agree = 0
    for slot_index, row in enumerate(factory_rows):
        if slot_index >= len(rom_names):
            break
        if names_match(rom_names[slot_index], decode_patch_name(row)):
            name_agree += 1
    print(f"names vs PatchNames_ROM: {name_agree}/{min(row_count, 100)}")
    if row_count != 100 or name_agree < 100:
        exit_code = 1

    if args.syx:
        syx_patches = load_voice_dumps_from_syx(args.syx)
        try:
            require_voice_bank(syx_patches, label=args.syx.name)
        except ValueError as error:
            print(f"error: {error}", file=sys.stderr)
            return 1

        tone_slots_diff = 0
        name_byte_diffs = 0
        decoded_name_mismatches = 0
        rows = []
        for slot_index in range(100):
            factory_patch = factory_rows[slot_index]
            syx_patch = syx_patches[slot_index]
            tone_diff = factory_patch[8:] != syx_patch[8:]
            name_byte_diff = factory_patch[:8] != syx_patch[:8]
            if tone_diff:
                tone_slots_diff += 1
            if name_byte_diff:
                name_byte_diffs += 1
            factory_name = decode_patch_name(factory_patch)
            syx_name = decode_patch_name(syx_patch)
            if not names_match(factory_name, syx_name):
                decoded_name_mismatches += 1
            if tone_diff or name_byte_diff or not names_match(factory_name, syx_name):
                rows.append(
                    (
                        slot_index,
                        "tone" if tone_diff else "name",
                        factory_name.strip(),
                        syx_name.strip(),
                    )
                )

        print(
            f"tone bytes (8-{VOICE_BYTES - 1}) vs syx: {tone_slots_diff} slots differ "
            f"(expected 0 after import)"
        )
        print(
            f"name bytes (0-7) vs syx: {name_byte_diffs} slots differ "
            f"(expected after apply_rom_patch_names; syx uses BNKx:nn placeholders)"
        )
        print(
            f"decoded names vs syx: {decoded_name_mismatches} slots differ "
            f"(informational; ROM names are authoritative)"
        )
        if tone_slots_diff:
            exit_code = 1
        if args.csv_out:
            with args.csv_out.open("w", newline="") as handle:
                writer = csv.writer(handle)
                writer.writerow(["slot", "diff_kind", "factory_name", "syx_name"])
                writer.writerows(rows)
            print(f"wrote {args.csv_out}")

    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
