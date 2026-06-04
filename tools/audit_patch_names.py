#!/usr/bin/env python3
"""Regenerate Matrix1000_patch_names_audit.csv from firmware + OCR column."""

from __future__ import annotations

import argparse
import csv
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))

from matrix_sysex_codec import (  # noqa: E402
    decode_patch_name,
    names_match,
    normalize_name,
    parse_factory_bank,
    parse_patch_names_rom,
)

BANK_TITLES = {
    2: "Synth #1",
    3: "Synth #2",
    4: "Wood+Brass",
    5: "Horns+Leads",
    6: "Strings",
    7: "Basses",
    8: "Effects",
    9: "Keyboards",
}


def load_ocr_column(path: Path) -> dict:
    if not path.is_file():
        return {}
    ocr = {}
    with path.open(newline="") as handle:
        reader = csv.DictReader(handle)
        for row in reader:
            key = (int(row["bank"]), int(row["patch_in_bank"]))
            ocr[key] = row.get("patchbook_ocr", "").strip()
    return ocr


def classify(pn: str, ocr: str, syx: str, *, has_row: bool) -> tuple[str, str, str]:
    if not has_row:
        return "syx_missing_row", "low", "No PatchFactory row at this index"
    pn_m = names_match(pn, pn)
    ocr_m = names_match(ocr, ocr) if ocr else True
    syx_m = names_match(syx, syx) if syx else True
    if names_match(pn, ocr) and names_match(pn, syx) and names_match(ocr, syx):
        return "all_agree", "high", ""
    if names_match(ocr, syx) and not names_match(pn, syx):
        return "ocr_syx_vs_pn", "medium", "PatchNames_ROM differs from OCR+sysex"
    if names_match(pn, syx) and not names_match(pn, ocr):
        return "pn_syx_vs_ocr", "medium", "OCR likely wrong"
    if names_match(pn, ocr) and not names_match(pn, syx):
        return "pn_ocr_vs_syx", "low", "PatchFactory bytes 0-7 differ from names/OCR"
    if names_match(pn, ocr):
        return "pn_vs_ocr", "low", ""
    return "all_differ", "low", "All three sources disagree"


def duplicate_map(names: list, global_base: int) -> dict:
    by_norm: dict = defaultdict(list)
    for index, name in enumerate(names):
        by_norm[normalize_name(name)].append(global_base + index)
    out = {}
    for indices in by_norm.values():
        if len(indices) < 2:
            continue
        for global_index in indices:
            out[global_index] = ",".join(str(value) for value in indices if value != global_index)
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--factory-ino",
        type=Path,
        default=ROOT / "factory_patch.ino",
    )
    parser.add_argument(
        "--ocr-csv",
        type=Path,
        default=ROOT / "tools" / "Matrix1000_patch_names_audit.csv",
        help="Existing audit CSV (patchbook_ocr column reused)",
    )
    parser.add_argument(
        "--out-csv",
        type=Path,
        default=ROOT / "tools" / "Matrix1000_patch_names_audit.csv",
    )
    parser.add_argument(
        "--legend",
        type=Path,
        default=ROOT / "tools" / "Matrix1000_patch_names_audit_legend.txt",
    )
    args = parser.parse_args()

    factory_text = args.factory_ino.read_text()
    rom_names = parse_patch_names_rom(factory_text)
    ocr_by_slot = load_ocr_column(args.ocr_csv)

    rows_out = []
    status_counts: dict = defaultdict(int)

    for bank_number in range(2, 10):
        try:
            factory_rows = parse_factory_bank(factory_text, bank_number)
        except ValueError:
            factory_rows = []
        row_count = len(factory_rows)
        names = rom_names[bank_number]
        global_base = bank_number * 100
        syx_dup = duplicate_map(
            [decode_patch_name(row) if index < len(factory_rows) else "" for index, row in enumerate(factory_rows)],
            global_base,
        )
        ocr_dup = duplicate_map(names, global_base)

        for patch_in_bank in range(100):
            global_index = global_base + patch_in_bank
            pn = names[patch_in_bank] if patch_in_bank < len(names) else ""
            ocr = ocr_by_slot.get((bank_number, patch_in_bank), "")
            has_row = patch_in_bank < row_count
            syx_name = decode_patch_name(factory_rows[patch_in_bank]) if has_row else ""
            status, confidence, notes = classify(pn, ocr, syx_name, has_row=has_row)
            if row_count != 100:
                notes = f"PatchFactory_BANK{bank_number} has {row_count} patch rows in source"
                if status == "all_agree":
                    confidence = "high" if row_count == 100 else "low"
            status_counts[status] += 1
            rows_out.append(
                {
                    "global_index": global_index,
                    "bank": bank_number,
                    "patch_in_bank": patch_in_bank,
                    "bank_title": BANK_TITLES.get(bank_number, ""),
                    "patch_names_table": pn,
                    "patchbook_ocr": ocr,
                    "patchfactory_sysex": syx_name.strip(),
                    "patchfactory_row_count": row_count,
                    "match_status": status,
                    "confidence": confidence,
                    "notes": notes,
                    "recommended_name": "",
                    "reviewed_ok": "",
                    "ocr_duplicate_slots": ocr_dup.get(global_index, ""),
                    "sysex_duplicate_slots": syx_dup.get(global_index, ""),
                }
            )

    fieldnames = [
        "global_index",
        "bank",
        "patch_in_bank",
        "bank_title",
        "patch_names_table",
        "patchbook_ocr",
        "patchfactory_sysex",
        "patchfactory_row_count",
        "match_status",
        "confidence",
        "notes",
        "recommended_name",
        "reviewed_ok",
        "ocr_duplicate_slots",
        "sysex_duplicate_slots",
    ]
    with args.out_csv.open("w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows_out)

    legend_lines = [
        "Matrix-1000 patch name audit — column guide",
        "=" * 48,
        "",
        "Scope",
        "  Rows cover Matrix ROM banks 2–9 only (800 slots). Banks 0–1 are user RAM with no factory name table in firmware.",
        "",
        "Sources",
        "  patch_names_table   — PatchNames_ROM[][] in factory_patch.ino (reference strings)",
        "  patchbook_ocr       — Oberheim patchbook PDF via pdftotext (OCR; can be wrong)",
        "  patchfactory_sysex  — First 8 bytes of PatchFactory_BANKn[][] in firmware (ROM dump)",
        "",
        "Golden rebuild",
        "  PatchFactory banks rebuilt from Matrix-6 factory MIDI (archive obmx6_1000/matrix6.1100patches.zip)",
        "  with factory_patch.ino fallback for M1000-only ROM slots not present on M6 cassette.",
        "",
        "Workflow",
        "  1. Sort/filter by match_status != all_agree",
        "  2. Set recommended_name (max 8 chars, space-padded as on synth)",
        "  3. Set reviewed_ok to y when done",
        "  4. Prefer patchfactory_sysex when confidence=high and bank has 100 rows",
        "  5. When patchfactory_row_count != 100, sysex slot numbers may be shifted — use patchbook + ears",
        "",
        "match_status",
        "  all_agree           — All three sources match (normalized)",
        "  pn_ocr_agree        — String table matches OCR (legacy bank 0 rows removed from CSV)",
        "  ocr_syx_vs_pn       — OCR and sysex agree; PatchNames table differs (fix table)",
        "  pn_syx_vs_ocr       — PatchNames and sysex agree; OCR likely wrong",
        "  pn_ocr_vs_syx       — PatchNames and OCR agree; sysex differs (often ROM array skew)",
        "  pn_vs_ocr           — Table vs OCR disagree (sysex agrees with one side)",
        "  all_differ          — All three disagree — needs manual decision",
        "  syx_missing_row     — No sysex row at this index (array too short)",
        "",
        "confidence",
        "  high   — all_agree on ROM banks with full sysex row",
        "  medium — ocr_syx_vs_pn (table wrong, ROM+book agree)",
        "  low    — syx missing rows, pn_ocr_vs_syx, all_differ, or bank row count != 100",
        "",
        "Current totals (ROM banks 2–9, 800 rows)",
    ]
    total_line = "  " + " | ".join(f"{key} {status_counts[key]}" for key in sorted(status_counts))
    legend_lines.append(total_line)
    legend_lines.append("")
    args.legend.write_text("\n".join(legend_lines) + "\n")

    print(f"wrote {args.out_csv} ({len(rows_out)} rows)")
    print(f"wrote {args.legend}")
    print("status:", dict(status_counts))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
