#!/usr/bin/env bash
# MATRIX-Ctrlr one-shot setup: host-tool checks, Arduino cores/libs, platform.local.txt, optional compile.
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SKETCH_DIR="${REPO_DIR}"
FQBN_DEFAULT="arduino:avr:mega"
FQBN="${FQBN:-$FQBN_DEFAULT}"
DO_COMPILE=0
DO_CLEAN=0

usage() {
  echo "Usage: $0 [--compile] [--clean] [--fqbn <platform:arch:board>]"
  echo ""
  echo "  --compile   Build sketch after dependency setup"
  echo "  --clean     Pass --clean to arduino-cli compile (use on first setup after platform.local.txt)"
  echo ""
  echo "Install host tools first; see tools/HOST_PACKAGES.md"
}

ensure_host_tools() {
  local missing=0
  local tool

  for tool in arduino-cli git python3; do
    if ! command -v "${tool}" >/dev/null 2>&1; then
      echo "MISSING: ${tool}"
      missing=1
    fi
  done

  if ! python3 -c "import serial" >/dev/null 2>&1; then
    echo "MISSING: Python module 'serial' (pyserial)"
    missing=1
  fi

  if [[ "${missing}" -ne 0 ]]; then
    echo ""
    echo "Install the tools above using your system package manager or pip."
    echo "See: ${REPO_DIR}/tools/HOST_PACKAGES.md"
    exit 1
  fi
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --compile)
      DO_COMPILE=1
      shift
      ;;
    --clean)
      DO_CLEAN=1
      shift
      ;;
    --fqbn)
      if [[ $# -lt 2 ]]; then
        echo "ERROR: --fqbn requires a value"
        exit 1
      fi
      FQBN="$2"
      shift 2
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Unknown argument: $1"
      usage
      exit 1
      ;;
  esac
done

# shellcheck source=tools/setup_arduino_libs.sh
source "${REPO_DIR}/tools/setup_arduino_libs.sh"

arduino_prepend_path_hints
ensure_host_tools
arduino_ensure_sketch_layout
arduino_install_cores_and_libs
arduino_ensure_serial_rx_buffer
arduino_ensure_srio

echo "==> Dependency setup complete"
echo "Sketch dir: ${SKETCH_DIR}"
echo "FQBN:       ${FQBN}"

if [[ "${DO_COMPILE}" -eq 1 ]]; then
  arduino_run_compile
else
  echo "Run: $0 --compile"
  echo "  First time after platform.local.txt: $0 --compile --clean"
fi
