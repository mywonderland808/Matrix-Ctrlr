#!/usr/bin/env bash
# Legacy entry point; prefer ./setup.sh from the repository root.
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SKETCH_DIR="${REPO_DIR}"
FQBN_DEFAULT="arduino:avr:mega"
FQBN="${FQBN:-$FQBN_DEFAULT}"
DO_COMPILE=0
DO_CLEAN=0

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
      echo "Usage: $0 [--compile] [--clean] [--fqbn <platform:arch:board>]"
      echo "Prefer: ./setup.sh [--compile] [--clean]"
      exit 0
      ;;
    *)
      echo "Unknown argument: $1"
      echo "Usage: $0 [--compile] [--clean] [--fqbn <platform:arch:board>]"
      echo "Prefer: ./setup.sh [--compile] [--clean]"
      exit 1
      ;;
  esac
done

# shellcheck source=tools/setup_arduino_libs.sh
source "${REPO_DIR}/tools/setup_arduino_libs.sh"

arduino_prepend_path_hints

if ! command -v arduino-cli >/dev/null 2>&1; then
  echo "ERROR: arduino-cli is not installed or not in PATH."
  echo "See tools/HOST_PACKAGES.md or run ./setup.sh after installing host tools."
  exit 1
fi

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
  echo "Run this next to test compile:"
  echo "  ./setup.sh --compile"
fi
