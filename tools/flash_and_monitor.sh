#!/usr/bin/env bash
# Upload firmware to the Mega, wait for USB reconnect, then open the serial monitor.
# Default: compile + upload + monitor. Use --upload-only when the sketch is already built.
# Do not chain upload|monitor in one line — the port re-enumerates and garbles the first seconds.
#
# Usage:
#   ./tools/flash_and_monitor.sh [serial_port]
#   ./tools/flash_and_monitor.sh --upload-only [serial_port]
#   MATRIX_SERIAL_PORT=/dev/cu.usbmodem* ./tools/flash_and_monitor.sh --upload-only
set -euo pipefail

cd "$(dirname "$0")/.."
# shellcheck source=serial_env.sh
source "$(dirname "$0")/serial_env.sh"

UPLOAD_ONLY=0
PORT_ARG=()

usage() {
  sed -n '2,9p' "$0" | sed 's/^# \{0,1\}//'
  echo
  echo "Options:"
  echo "  --upload-only, -u   Skip arduino-cli compile (upload + monitor only)"
  echo "  -h, --help         Show this message"
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --upload-only|-u)
      UPLOAD_ONLY=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    --)
      shift
      break
      ;;
    -*)
      echo "Unknown option: $1" >&2
      usage >&2
      exit 1
      ;;
    *)
      PORT_ARG+=("$1")
      shift
      ;;
  esac
done

matrix_resolve_serial_port "${PORT_ARG[@]:-}" || exit 1
PORT="${MATRIX_SERIAL_PORT}"
FQBN="${FQBN:-arduino:avr:mega}"

if [[ "${UPLOAD_ONLY}" -eq 0 ]]; then
  echo "# compile..."
  arduino-cli compile --fqbn "$FQBN" .
else
  echo "# upload-only (skip compile)..."
fi

echo "# upload to $PORT..."
arduino-cli upload -p "$PORT" --fqbn "$FQBN" .

echo "# waiting for USB serial (8s)..."
sleep 8

echo "# monitor @ 115200 (Ctrl+C to quit). Press CPU_RESET once, wait for 'End of Boot.'"
exec arduino-cli monitor -p "$PORT" --config baudrate=115200,dtr=off,rts=off --timestamp
