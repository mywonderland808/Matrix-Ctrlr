#!/usr/bin/env bash
# Build, upload, wait for USB reconnect, then open serial monitor.
# Do not chain upload|monitor in one line — the port re-enumerates and garbles the first seconds.
set -euo pipefail
cd "$(dirname "$0")/.."
# shellcheck source=serial_env.sh
source "$(dirname "$0")/serial_env.sh"
matrix_resolve_serial_port "${1:-}" || exit 1
PORT="${MATRIX_SERIAL_PORT}"
FQBN="${FQBN:-arduino:avr:mega}"

echo "# compile..."
arduino-cli compile --fqbn "$FQBN" .

echo "# upload to $PORT..."
arduino-cli upload -p "$PORT" --fqbn "$FQBN" .

echo "# waiting for USB serial (8s)..."
sleep 8

echo "# monitor @ 115200 (Ctrl+C to quit). Press CPU_RESET once, wait for 'End of Boot.'"
exec arduino-cli monitor -p "$PORT" --config baudrate=115200,dtr=off,rts=off --timestamp
