#!/usr/bin/env python3
"""Refactor factory_patch.ino: drop BANK1, ROM-only PatchNames, apply CSV name fixes."""
import csv
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
INO = ROOT / "factory_patch.ino"
CSV = ROOT / "tools" / "Matrix1000_patch_names_audit.csv"


def load_fixes():
    fixes = {}
    with CSV.open() as f:
        for r in csv.DictReader(f):
            bank = int(r["bank"])
            if bank < 2:
                continue
            patch = int(r["patch_in_bank"])
            pn = r["patch_names_table"].strip()
            ocr = r["patchbook_ocr"].strip()
            syx = r["patchfactory_sysex"].strip().strip('"')
            st = r["match_status"]
            conf = r["confidence"]
            new_name = None
            if st == "ocr_syx_vs_pn":
                new_name = syx if syx and syx != "(not in repo)" else ocr
            elif st == "pn_vs_ocr":
                new_name = ocr
            if new_name and new_name not in ("(not in repo)", ""):
                new_name = new_name[:8].ljust(8)
                if new_name != pn:
                    fixes[(bank, patch)] = new_name
    return fixes


def extract_patch_names_banks(text):
    m = re.search(
        r"const unsigned char PatchNames\[10\]\[100\]\[134\] PROGMEM\s*=\s*\{",
        text,
    )
    if not m:
        raise SystemExit("PatchNames block not found")
    start = m.end()
    depth = 1
    i = start
    while i < len(text) and depth:
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
        i += 1
    block = text[start : i - 1]
    banks = []
    depth = 0
    cur_start = None
    for j, c in enumerate(block):
        if c == "{":
            if depth == 0:
                cur_start = j + 1
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0 and cur_start is not None:
                banks.append(block[cur_start:j].strip())
                cur_start = None
    if len(banks) != 10:
        raise SystemExit(f"expected 10 bank blocks, got {len(banks)}")
    return banks


def parse_name_lines(bank_body):
    names = []
    for line in bank_body.splitlines():
        line = line.strip()
        if not line.startswith('"'):
            continue
        nm = re.match(r'"([^"]*)"', line)
        if nm:
            names.append(nm.group(1))
    return names


def main():
    fixes = load_fixes()
    text = INO.read_text()
    banks = extract_patch_names_banks(text)
    rom_banks = banks[2:10]
    rom_names = []
    for bi, body in enumerate(rom_banks):
        bank = bi + 2
        names = parse_name_lines(body)
        if len(names) != 100:
            print(f"warning bank {bank}: {len(names)} names")
        while len(names) < 100:
            names.append("        ")
        for patch in range(100):
            if (bank, patch) in fixes:
                names[patch] = fixes[(bank, patch)]
        rom_names.append(names)

    # Remove PatchFactory_BANK1
    text = re.sub(
        r"const unsigned char PatchFactory_BANK1\[100\]\[134\] PROGMEM =.*?^const unsigned char PatchFactory_BANK2",
        "const unsigned char PatchFactory_BANK2",
        text,
        count=1,
        flags=re.MULTILINE | re.DOTALL,
    )

    # Replace BankType header
    banktype_new = """/* ROM factory bank labels (Matrix banks 2-9). User RAM banks 0-1 have no factory name table. */
const char BankType2[] PROGMEM = {"SYNTH1"};
const char BankType3[] PROGMEM = {"SYNTH2"};
const char BankType4[] PROGMEM = {"WD+HRN"};
const char BankType5[] PROGMEM = {"HRN+LD"};
const char BankType6[] PROGMEM = {"STRING"};
const char BankType7[] PROGMEM = {"BASSES"};
const char BankType8[] PROGMEM = {"FX+PRC"};
const char BankType9[] PROGMEM = {"KEYBRD"};
const char * const BankType_ROM[] PROGMEM =
{
  BankType2,
  BankType3,
  BankType4,
  BankType5,
  BankType6,
  BankType7,
  BankType8,
  BankType9
};

"""
    text = re.sub(
        r"const char BankType0\[\].*?const char \* const BankType\[\] PROGMEM =\s*\{[^}]+\};\s*\n",
        banktype_new,
        text,
        count=1,
        flags=re.DOTALL,
    )

    # Build PatchNames_ROM block
    lines = [
        "",
        "/* Factory ROM patch names (Matrix banks 2-9). Banks 0-1 are user RAM — use bankstick / BNKx:yz. */",
        "const char PatchNames_ROM[MATRIX_ROM_BANK_COUNT][100][9] PROGMEM =",
        "{",
    ]
    bank_labels = ["SYNTH1", "SYNTH2", "WD+HRN", "HRN+LD", "STRING", "BASSES", "FX+PRC", "KEYBRD"]
    for bi, names in enumerate(rom_names):
        lines.append("  { // bank %d %s" % (bi + 2, bank_labels[bi]))
        for pi, nm in enumerate(names):
            esc = nm.replace("\\", "\\\\").replace('"', '\\"')
            comment = ""
            if (bi + 2, pi) in fixes:
                comment = " // name fix from audit"
            lines.append('    "%s",%s' % (esc, comment))
        lines.append("  },")
    lines.append("};")
    lines.append("")
    patchnames_rom = "\n".join(lines)

    text = re.sub(
        r"\s*const unsigned char BankNames\[10\]\[6\] PROGMEM =.*?const unsigned char PatchNames\[10\]\[100\]\[134\] PROGMEM =.*?\n  \};\s*\n",
        "\n" + patchnames_rom + "\n",
        text,
        count=1,
        flags=re.DOTALL,
    )

    INO.write_text(text)
    print(f"Wrote {INO}, applied {len(fixes)} name fixes")


if __name__ == "__main__":
    main()
