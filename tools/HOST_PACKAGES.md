# Host packages (MATRIX-Ctrlr)

`setup.sh` checks for these tools but does **not** install them. Use any package manager you prefer (MacPorts, Homebrew, pacman, apt, pip).

## Required

| Tool | Purpose |
|------|---------|
| `arduino-cli` | Compile, upload, `board list` |
| `git` | Clone `EEPROM24LC256_512` during setup |
| `python3` | Scripts under `tools/` |
| Python module `serial` (pyserial) | USB hostlink import, serial port auto-detect |

Verify:

```bash
arduino-cli version
git --version
python3 --version
python3 -c "import serial; print(serial.__version__)"
```

## Example installs (pick one line per tool)

### Arch / Manjaro (pacman)

```bash
sudo pacman -S arduino-cli git python-pyserial
```

### macOS — MacPorts

```bash
sudo port install arduino-cli git python313 py313-serial
```

Use the same Python major version for `python3` and `py313-serial`.

### macOS — Homebrew

```bash
brew install arduino-cli git python@3
pip3 install pyserial
```

### Debian / Ubuntu

```bash
sudo apt install arduino-cli git python3 python3-serial
```

If `python3-serial` is unavailable:

```bash
pip3 install --user pyserial
```

### pip only (any OS)

```bash
pip3 install pyserial
```

`arduino-cli` and `git` still need a system or brew/port package.

## After host tools are installed

```bash
git clone <url> Matrix_Ctrlr
cd Matrix_Ctrlr
# Copy SRIO_mxctr → $(arduino-cli config get directories.user)/libraries/SRIO_mxctr/
./setup.sh --compile --clean
```

See [ARDUINO_CLI_SETUP.md](../ARDUINO_CLI_SETUP.md) for SRIO, upload, and serial port notes.
