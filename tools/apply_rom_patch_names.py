#!/usr/bin/env python3
"""Set patch name bytes 0-7 from PatchNames_ROM; leave tone bytes 8-133 unchanged."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))

from import_patchfactory_from_sysex import emit_bank_array, replace_bank_block  # noqa: E402
from matrix_sysex_codec import encode_patch_name, parse_factory_bank, parse_patch_names_rom  # noqa: E402


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--factory-ino",
        type=Path,
        default=ROOT / "factory_patch.ino",
    )
    parser.add_argument(
        "--first-bank",
        type=int,
        default=2,
        help="First ROM bank (default 2)",
    )
    parser.add_argument(
        "--last-bank",
        type=int,
        default=9,
        help="Last ROM bank inclusive (default 9)",
    )
    args = parser.parse_args()

    text = args.factory_ino.read_text()
    names = parse_patch_names_rom(text)
    fixed = 0

    for bank_number in range(args.first_bank, args.last_bank + 1):
        rows = parse_factory_bank(text, bank_number)
        for slot_index in range(100):
            encoded = encode_patch_name(names[bank_number][slot_index])
            if rows[slot_index][:8] == encoded:
                continue
            rows[slot_index] = encoded + rows[slot_index][8:]
            fixed += 1
        patches = {index: rows[index] for index in range(100)}
        text = replace_bank_block(text, bank_number, emit_bank_array(bank_number, patches))

    args.factory_ino.write_text(text)
    print(f"updated {args.factory_ino} ({fixed} name fields on banks {args.first_bank}-{args.last_bank})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
