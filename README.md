# Matrix-Ctrlr

MATRIX-Ctrlr firmware project for Arduino Mega.

## Clone

The repository directory must match the primary sketch file (`Matrix_Ctrlr.ino`):

```bash
git clone <url> Matrix_Ctrlr
cd Matrix_Ctrlr
```

## Build setup

1. Install host tools — [tools/HOST_PACKAGES.md](tools/HOST_PACKAGES.md) (`arduino-cli`, `git`, `python3`, pyserial).
2. Place `SRIO_mxctr` in the arduino-cli user libraries folder (see `arduino-cli config get directories.user`; on macOS that is `~/Documents/Arduino/libraries/SRIO_mxctr/`).
3. Run setup from the repository root:

```bash
chmod +x ./setup.sh
./setup.sh --compile --clean
```

Full details: [ARDUINO_CLI_SETUP.md](ARDUINO_CLI_SETUP.md).

Upload and serial monitor (port auto-detect when connected):

```bash
./tools/upload_then_monitor.sh
```

## Optional

- Open [Matrix_Ctrlr.code-workspace](Matrix_Ctrlr.code-workspace) in VS Code.
- Migrate Cursor chat history between machines: [docs/CURSOR_HISTORY_MIGRATION.md](docs/CURSOR_HISTORY_MIGRATION.md).
