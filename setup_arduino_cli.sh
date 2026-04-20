#!/usr/bin/env bash
set -euo pipefail

# MATRIX-Ctrlr bootstrap for arduino-cli on Linux/macOS.
# Installs required core and libraries, including non-indexed custom libs.

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SKETCH_DIR="${REPO_DIR}"
FQBN_DEFAULT="arduino:avr:mega"
FQBN="${FQBN:-$FQBN_DEFAULT}"
DO_COMPILE=0

while [[ $# -gt 0 ]]; do
  case "$1" in
    --compile)
      DO_COMPILE=1
      shift
      ;;
    --fqbn)
      FQBN="$2"
      shift 2
      ;;
    *)
      echo "Unknown argument: $1"
      echo "Usage: $0 [--compile] [--fqbn <platform:arch:board>]"
      exit 1
      ;;
  esac
done

if ! command -v arduino-cli >/dev/null 2>&1; then
  echo "ERROR: arduino-cli is not installed or not in PATH."
  echo "Install instructions: https://arduino.github.io/arduino-cli/latest/installation/"
  exit 1
fi

echo "==> Updating Arduino index"
arduino-cli core update-index
arduino-cli lib update-index

echo "==> Installing AVR core (${FQBN})"
arduino-cli core install arduino:avr

echo "==> Installing index-based libraries"
arduino-cli lib install elapsedMillis || true
arduino-cli lib install TimerThree || true
arduino-cli lib install "MIDI Library" || true
arduino-cli lib install hd44780 || true
arduino-cli lib install uClock || true
arduino-cli lib install Encoder || true
arduino-cli lib install LiquidCrystal || true

LIB_DIR="${HOME}/Arduino/libraries"
mkdir -p "${LIB_DIR}"

echo "==> Ensuring custom library: SRIO_mxctr"
if [[ ! -f "${LIB_DIR}/SRIO_mxctr/SRIO_mxctr.h" ]]; then
  echo "ERROR: ${LIB_DIR}/SRIO_mxctr/SRIO_mxctr.h not found."
  echo "Please place the custom Alpes Machines library at:"
  echo "  ${LIB_DIR}/SRIO_mxctr/"
  exit 1
fi

echo "==> Installing custom EEPROM24LC256_512 library from GitHub"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_DIR}"' EXIT
git clone --depth 1 "https://github.com/mikeneiderhauser/I2C-EEPROM-Arduino.git" "${TMP_DIR}/I2C-EEPROM-Arduino"
rm -rf "${LIB_DIR}/EEPROM24LC256_512"
cp -R "${TMP_DIR}/I2C-EEPROM-Arduino/EEPROM24LC256_512" "${LIB_DIR}/EEPROM24LC256_512"

echo "==> Dependency setup complete"
echo "Sketch dir: ${SKETCH_DIR}"
echo "FQBN:       ${FQBN}"

if [[ "${DO_COMPILE}" -eq 1 ]]; then
  echo "==> Compiling sketch"
  arduino-cli compile --fqbn "${FQBN}" "${SKETCH_DIR}"
  echo "Compile OK."
else
  echo "Run this next to test compile:"
  echo "  arduino-cli compile --fqbn \"${FQBN}\" \"${SKETCH_DIR}\""
fi
