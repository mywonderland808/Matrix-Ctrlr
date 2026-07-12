# Matrix-Ctrlr

Open-source firmware for the **Matrix-Ctrlr** — a MIDI performance controller for Oberheim Matrix synthesizers (Matrix-6, Matrix-1000, and related setups). Runs on **Arduino Mega** and drives the front-panel LCD, encoders, soft keys, and multi-port DIN MIDI routing.

**Firmware version:** 1.5 · **Branch:** `matrix-reloaded`

## About this repository

This is a development fork of [AlpesMachines/Matrix-Ctrlr](https://github.com/AlpesMachines/Matrix-Ctrlr), extended with performance features, safer boot/storage behavior, and a reworked ARP/sequencer workflow. Upstream created the original hardware and firmware base; this branch carries ongoing firmware work toward release **1.5**.

See [CHANGELOG.md](CHANGELOG.md) for the full release notes (compared to `Matrix-Ctrlr-1.42`).

### Highlights in this branch

- **Global ARP & SEQ presets** — 16 slots per engine in EEPROM, decoupled from patches; preset hub with WYSIWYG load
- **Chord memory** — four learnable slots (`CHD`), ARP hold integration, chord/SEQ exclusivity
- **Swing (SWG)** — pair-preserving shuffle shared by ARP and SEQ; transpose on a dedicated page
- **CONFIGURE rework** — four-page GLB layout, Matrix-1000 masters capture/dump, zone editor, boot test mode (F1+F2)
- **Sequencer workflow** — REC/play on F2, play direction presets, non-destructive length, scrub engine
- **Stability** — safer EEPROM init, boot settle, I2C timeout, routing and panel fixes across 140+ commits

## Clone

The repository directory must match the primary sketch file (`Matrix_Ctrlr.ino`):

```bash
git clone https://github.com/mywonderland808/Matrix-Ctrlr.git Matrix_Ctrlr
cd Matrix_Ctrlr
git checkout matrix-reloaded   # firmware 1.5 development line
```

## Hardware MIDI

Only **Core** and **Matrix port A** have DIN **input and output** on the controller PCB. **Ports B, C, and D are output-only** (no synth reply path). See [docs/HARDWARE_MIDI_PORTS.md](docs/HARDWARE_MIDI_PORTS.md).

**CONFIGURE → MST** — Matrix-1000 masters only (port A must be **1K** in **DEV**; not Matrix-6). Capture on port A; wire dumps **351** or **355** B. Limits and legacy M6 behavior: [docs/M1000_MASTERS_SYSEX.md](docs/M1000_MASTERS_SYSEX.md).

## Build setup

1. Install host tools — [docs/HOST_PACKAGES.md](docs/HOST_PACKAGES.md) (`arduino-cli`, `git`, `python3`, pyserial).
2. Place `SRIO_mxctr` in the arduino-cli user libraries folder (see `arduino-cli config get directories.user`; on macOS that is `~/Documents/Arduino/libraries/SRIO_mxctr/`).
3. Run setup from the repository root:

```bash
chmod +x ./setup.sh
./setup.sh --compile --clean
```

Full details: [docs/ARDUINO_CLI_SETUP.md](docs/ARDUINO_CLI_SETUP.md).

Upload and serial monitor (port auto-detect when connected):

```bash
./tools/flash_and_monitor.sh                 # compile, upload, monitor
./tools/flash_and_monitor.sh --upload-only   # upload + monitor only
./tools/serial_monitor.sh                    # monitor only
```

## Documentation

| Resource | Purpose |
|----------|---------|
| [docs/README.md](docs/README.md) | Documentation index |
| [CHANGELOG.md](CHANGELOG.md) | Release notes (1.5 vs 1.42) |
| [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) | Detailed QA and edge cases |
| [docs/TEST_PLAN.md](docs/TEST_PLAN.md) | Pre-merge tester manual |
| [TODO.md](TODO.md) | Future ideas backlog |

## License

MIT License — see [LICENSE](LICENSE). Copyright (c) 2017 Alpes Machines.

## Optional

- Open [Matrix_Ctrlr.code-workspace](Matrix_Ctrlr.code-workspace) in VS Code.
