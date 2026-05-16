#!/usr/bin/env python3
"""Import PatchFactory_BANK2..9 PROGMEM tables from golden Oberheim voice SysEx."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path
from typing import Dict, List

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))

from matrix_sysex_codec import (  # noqa: E402
    CMD_VOICE_DUMP,
    format_patch_row,
    parse_voice_dump,
    require_voice_bank,
    split_sysex_messages,
)


def emit_bank_array(bank_number: int, patches: Dict[int, List[int]]) -> str:
    lines = [
        f"const unsigned char PatchFactory_BANK{bank_number}[100][134] PROGMEM =",
        "{",
    ]
    bank_labels = {
        2: "BANK2",
        3: "BANK3",
        4: "BANK4",
        5: "BANK5",
        6: "BANK6",
        7: "BANK7",
        8: "BANK8",
        9: "BANK9",
    }
    lines[1] = f"{{ // {bank_labels.get(bank_number, f'BANK{bank_number}')}"
    for patch_index in range(100):
        if patch_index not in patches:
            raise ValueError(f"bank {bank_number}: missing patch {patch_index}")
        lines.append(format_patch_row(patches[patch_index], patch_index))
    lines.append("};")
    return "\n".join(lines)


def replace_bank_block(factory_text: str, bank_number: int, new_block: str) -> str:
    anchor = f"const unsigned char PatchFactory_BANK{bank_number}[100][134] PROGMEM ="
    start = factory_text.find(anchor)
    if start < 0:
        raise ValueError(f"PatchFactory_BANK{bank_number} block not found in factory_patch.ino")
    brace = factory_text.find("{", start)
    if brace < 0:
        raise ValueError(f"PatchFactory_BANK{bank_number} opening brace not found")
    depth = 0
    end = brace
    for index in range(brace, len(factory_text)):
        char = factory_text[index]
        if char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                end = index + 1
                if end < len(factory_text) and factory_text[end] == ";":
                    end += 1
                break
    else:
        raise ValueError(f"PatchFactory_BANK{bank_number} closing brace not found")
    return factory_text[:start] + new_block + factory_text[end:]


def load_bank_from_syx(path: Path, *, bank_number: int) -> Dict[int, List[int]]:
    raw = path.read_bytes()
    messages = split_sysex_messages(raw)
    patches: Dict[int, List[int]] = {}
    ignored = 0
    for message in messages:
        if len(message) >= 4 and message[1] == 0x10 and message[2] == 0x06 and message[3] != CMD_VOICE_DUMP:
            ignored += 1
            continue
        parsed = parse_voice_dump(message)
        if parsed is None:
            ignored += 1
            continue
        patch_index, patch = parsed
        if patch_index > 99:
            print(f"warning: {path.name}: ignoring patch index {patch_index}", file=sys.stderr)
            continue
        patches[patch_index] = patch
    if ignored:
        print(f"{path.name}: ignored {ignored} non-voice messages", file=sys.stderr)
    require_voice_bank(patches, label=path.name)
    return patches


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "syx",
        nargs="*",
        type=Path,
        help="SysEx files (use --bank when one file per invocation)",
    )
    parser.add_argument(
        "--bank",
        type=int,
        action="append",
        dest="banks",
        help="Matrix bank number (2-9) in same order as syx arguments",
    )
    parser.add_argument(
        "--banks-dir",
        type=Path,
        help="Import bank_02.syx .. bank_09.syx from directory",
    )
    parser.add_argument(
        "--factory-ino",
        type=Path,
        default=ROOT / "factory_patch.ino",
    )
    parser.add_argument(
        "--header-dir",
        type=Path,
        help="Optional: write factory_patch_bankN.h instead of editing factory_patch.ino",
    )
    args = parser.parse_args()

    bank_to_syx: Dict[int, Path] = {}
    if args.banks_dir:
        for bank_number in range(2, 10):
            path = args.banks_dir / f"bank_{bank_number:02d}.syx"
            if not path.is_file():
                print(f"error: missing {path}", file=sys.stderr)
                return 1
            bank_to_syx[bank_number] = path
    elif args.syx:
        if args.banks and len(args.banks) != len(args.syx):
            print("error: --bank count must match syx file count", file=sys.stderr)
            return 1
        for index, syx_path in enumerate(args.syx):
            bank_number = args.banks[index] if args.banks else index + 2
            bank_to_syx[bank_number] = syx_path
    else:
        parser.error("provide syx files or --banks-dir")

    factory_text = args.factory_ino.read_text()
    for bank_number in sorted(bank_to_syx):
        syx_path = bank_to_syx[bank_number]
        patches = load_bank_from_syx(syx_path, bank_number=bank_number)
        block = emit_bank_array(bank_number, patches)
        if args.header_dir:
            args.header_dir.mkdir(parents=True, exist_ok=True)
            header_path = args.header_dir / f"factory_patch_bank{bank_number}.h"
            header_path.write_text(block + "\n")
            print(f"wrote {header_path}")
        else:
            factory_text = replace_bank_block(factory_text, bank_number, block)
            print(f"bank {bank_number}: imported {syx_path.name}")

    if not args.header_dir:
        args.factory_ino.write_text(factory_text)
        print(f"updated {args.factory_ino}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
