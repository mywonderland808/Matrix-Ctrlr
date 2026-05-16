#!/usr/bin/env python3
"""Write manifest.json for golden bank_02..09.syx (Alpes M1000 or other voice dumps)."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))

from matrix_sysex_codec import (  # noqa: E402
    decode_patch_name,
    load_voice_dumps_from_syx,
    parse_patch_names_rom,
    require_voice_bank,
)

ALPES_M1000_URL = (
    "https://www.alpesmachines.net/index.php/matrix_ctrlr/resources"
)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--banks-dir",
        type=Path,
        default=ROOT / "tools/sysex_sources/banks",
    )
    parser.add_argument(
        "--factory-ino",
        type=Path,
        default=ROOT / "factory_patch.ino",
    )
    parser.add_argument(
        "--source",
        default="alpes_m1000",
        help="Provenance tag stored per slot (default: alpes_m1000)",
    )
    parser.add_argument(
        "--manifest",
        type=Path,
        default=ROOT / "tools/sysex_sources/banks/manifest.json",
    )
    args = parser.parse_args()

    rom_names = parse_patch_names_rom(args.factory_ino.read_text())
    manifest = {
        "golden_source": args.source,
        "golden_url": ALPES_M1000_URL,
        "banks": {},
    }

    for bank_number in range(2, 10):
        syx_name = f"bank_{bank_number:02d}.syx"
        syx_path = args.banks_dir / syx_name
        patches = load_voice_dumps_from_syx(syx_path)
        require_voice_bank(patches, label=syx_name)
        slots = []
        for slot_index in range(100):
            decoded = decode_patch_name(patches[slot_index]).strip()
            slots.append(
                {
                    "slot": slot_index,
                    "name": rom_names[bank_number][slot_index].strip(),
                    "source": args.source,
                    "syx_file": syx_name,
                    "decoded_name": decoded,
                }
            )
        manifest["banks"][str(bank_number)] = {
            "syx_file": syx_name,
            "source": args.source,
            "slots": slots,
        }

    args.manifest.write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"wrote {args.manifest}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
