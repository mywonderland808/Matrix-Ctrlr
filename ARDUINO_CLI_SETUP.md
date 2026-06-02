# Arduino CLI Setup

This project can be built with `arduino-cli` once required cores and libraries are installed.

The sketch folder and primary file are both named `Matrix_Ctrlr` (`Matrix_Ctrlr.ino`). Clone with `git clone <url> Matrix_Ctrlr` or rename an existing checkout so the directory basename matches.

## Quick start

From the repository root:

```bash
chmod +x ./setup_arduino_cli.sh
./setup_arduino_cli.sh --compile
```

This script will:

- install/update Arduino AVR core (`arduino:avr`)
- install required Library Manager dependencies
- install the external EEPROM library (`EEPROM24LC256_512`) from GitHub
- validate that the custom `SRIO_mxctr` library is present
- compile the sketch (if `--compile` is passed)

## Required custom library

`SRIO_mxctr` is not published in Arduino Library Manager and must be installed manually.

Place the library here:

```bash
~/Arduino/libraries/SRIO_mxctr/
```

Minimum required file:

```bash
~/Arduino/libraries/SRIO_mxctr/SRIO_mxctr.h
```

## Build manually

```bash
arduino-cli compile --fqbn arduino:avr:mega "$(git rev-parse --show-toplevel)"
```

## Upload manually

Find your board/port:

```bash
arduino-cli board list
```

Upload:

```bash
arduino-cli upload -p /dev/ttyACM0 --fqbn arduino:avr:mega "$(git rev-parse --show-toplevel)"
```

Replace `/dev/ttyACM0` with your detected serial port.
