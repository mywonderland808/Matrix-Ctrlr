# Matrix-1000 ROM bank SysEx sources

Golden rebuild inputs for `PatchFactory_BANK2`…`BANK9` in `factory_patch.ino`.

## Primary source (banks 2–9)

| Asset | Origin | Notes |
|-------|--------|--------|
| `banks/bank_02.syx` … `bank_09.syx` | [Alpes Machines Resources](https://www.alpesmachines.net/index.php/matrix_ctrlr/resources) — `MATRIX1000-factoryBank2.syx` … `Bank9.syx` | SysEx dump from a Matrix-1000; patch indices 0–99 per bank. Dumped names are placeholders (`BNK2: 00`, …); tone bytes are authoritative. |
| `banks/manifest.json` | `tools/write_m1000_bank_manifest.py` | Per-slot provenance (`alpes_m1000`) |

Optional local copies of the Alpes downloads: `alpes/m1000/` (see `alpes/README.md`). Canonical golden files live in `banks/`.

## External references (not in repo)

| Asset | URL | Notes |
|-------|-----|--------|
| Don Solaris `factory.zip` | [donsolaris.com M1000 factory](https://donsolaris.com/m1000/factory.zip) | Banks **0–1** RAM only |
| RetroSound patch book | [Google Drive](https://drive.google.com/drive/folders/170qQbB011hsMGehcppdHOex9ovVM10ta) | PDF name cross-check |
| linuxtech patch ROM | [Matrix 1000 ROM images](http://pkgrepo.linuxtech.net/files/Oberheim/Matrix_1000_ROM_images/) | 64 KiB BIN; not wire-format SysEx |

## Hardware capture (optional)

When a Matrix-1000 is available:

1. Patch UI: enable bank receive (`MIDI_ReceivingBank`, `MIDI_BankRequest` in `ui_patch.ino` / `Midi.ino`).
2. Capture **Core OUT** or MIDI log as raw `.syx` (100× `F0 10 06 01` messages per bank, indices 0–99).
3. Replace `banks/bank_NN.syx` and re-run the import steps below.

Decode contract matches `router.ino`: `EditBuffer[i] = (sysex[5+2*i+1]<<4) + (sysex[5+2*i]&0x0f)` for command `0x01` only (not edit-buffer `0x0d`).

## Regenerate firmware tables (from golden `banks/*.syx`)

```bash
python3 tools/import_patchfactory_from_sysex.py --banks-dir tools/sysex_sources/banks
python3 tools/apply_rom_patch_names.py
python3 tools/write_m1000_bank_manifest.py
python3 tools/audit_patch_names.py
```

Verify one bank (expect name-field diffs only vs `.syx`):

```bash
python3 tools/verify_patchfactory_bank.py --bank 3 --syx tools/sysex_sources/banks/bank_03.syx
```

Refresh checksums after replacing bank files:

```bash
sha256sum tools/sysex_sources/banks/bank_*.syx
```
