# Arduino CLI Setup

Build MATRIX-Ctrlr firmware with `arduino-cli` after host tools and libraries are in place.

The sketch folder and primary file are both named `Matrix_Ctrlr` (`Matrix_Ctrlr.ino`). Clone with:

```bash
git clone <url> Matrix_Ctrlr
cd Matrix_Ctrlr
```

## Quick start (all platforms)

1. Install host tools — see [tools/HOST_PACKAGES.md](tools/HOST_PACKAGES.md) (`arduino-cli`, `git`, `python3`, pyserial).
2. Copy custom library `SRIO_mxctr` into the arduino-cli user libraries directory (see below). On macOS that is not `~/Arduino/libraries`.
3. From the repository root:

```bash
chmod +x ./setup.sh
./setup.sh --compile --clean
```

Use `--clean` on the first run after `setup.sh` creates `platform.local.txt` (SysEx RX buffer fix).

Legacy entry point: `./setup_arduino_cli.sh` (same Arduino steps; use `./setup.sh` for host-tool checks).

## Host tools

`setup.sh` **checks only** — it does not run `sudo` or install packages. If something is missing, install it with MacPorts, Homebrew, pacman, apt, or pip, then re-run `setup.sh`.

| Tool | Purpose |
|------|---------|
| `arduino-cli` | Compile, upload, board list |
| `git` | EEPROM library clone during setup |
| `python3` + pyserial | `tools/import_patchfactory_serial.py`, port auto-detect |

Details and example commands: [tools/HOST_PACKAGES.md](tools/HOST_PACKAGES.md).

## Required custom library

`SRIO_mxctr` is not in Arduino Library Manager. Install manually under the path from:

```bash
arduino-cli config get directories.user
```

Typical layout:

| OS | User libraries dir |
|----|-------------------|
| macOS | `~/Documents/Arduino/libraries/SRIO_mxctr/SRIO_mxctr.h` |
| Linux | `~/Arduino/libraries/SRIO_mxctr/SRIO_mxctr.h` |

## SysEx RX buffer (`platform.local.txt`)

Matrix-1000 SysEx dumps need a larger hardware serial RX buffer than the AVR core default. `setup.sh` writes:

```text
<directories.data>/packages/arduino/hardware/avr/<version>/platform.local.txt
```

(`arduino-cli config get directories.data` — on macOS `~/Library/Arduino15`, on Linux `~/.arduino15`.)

with `build.extra_flags=-DSERIAL_RX_BUFFER_SIZE=256`. See the comment block at the top of `Matrix_Ctrlr.ino`. A project-root `build.opt` alone is not sufficient for arduino-cli 1.4.x.

## Build and upload manually

From the repository root:

```bash
arduino-cli compile --fqbn arduino:avr:mega .
arduino-cli board list
arduino-cli upload -p <port> --fqbn arduino:avr:mega .
```

Or use helper scripts (auto-detect port when the Mega is connected):

```bash
./tools/flash_and_monitor.sh
./tools/flash_and_monitor.sh --upload-only   # skip compile when already built
./tools/serial_monitor.sh
```

Override port: `MATRIX_SERIAL_PORT=/dev/ttyACM0 ./tools/flash_and_monitor.sh` or pass the device as the first argument.

## Hardware MIDI ports

| Path | Direction on PCB |
|------|------------------|
| Core (`MIDI3` / `Serial1`) | IN + OUT |
| Matrix A (`MIDI1` / `Serial3`) | IN + OUT |
| Matrix B (`MIDI2` / `Serial2`) | OUT only |
| Matrix C / D (`MIDI4` / `MIDI5`) | OUT only |

PATCH **GET** and **M1000** masters capture (**MST**, not Matrix-6) need a synth reply on **port A** (or Core proxy). Wire dumps are **351** or **355** bytes; see [docs/M1000_MASTERS_SYSEX.md](docs/M1000_MASTERS_SYSEX.md). Port wiring: [docs/HARDWARE_MIDI_PORTS.md](docs/HARDWARE_MIDI_PORTS.md).

## Serial ports by OS

| OS | Typical device | Notes |
|----|----------------|-------|
| Linux | `/dev/ttyACM0` | USB CDC; may be `ttyUSB*` on UART adapters |
| macOS | `/dev/cu.usbmodem*` | Prefer **`cu.*`** over `tty.*` for upload |

`tools/serial_env.sh` prefers `/dev/cu.*` on Darwin and uses `arduino-cli board list` when no port is given.

## Sketch naming and firmware version

- Folder name must match `Matrix_Ctrlr.ino` (Arduino sketch rule).
- Runtime version is `#define firmware` in `Matrix_Ctrlr.ino`, not the folder name.
- Release tags and `CHANGELOG.md` may still refer to version numbers (e.g. 1.42).

## Cursor AI history (optional)

Moving chats from another machine is not part of `setup.sh`. See [docs/CURSOR_HISTORY_MIGRATION.md](docs/CURSOR_HISTORY_MIGRATION.md).

## IDE workspace file

Open `Matrix_Ctrlr.code-workspace` in Cursor/VS Code, or open the `Matrix_Ctrlr` folder directly.
