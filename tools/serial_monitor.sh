#!/usr/bin/env bash
# USB serial monitor for Matrix Ctrlr debug @ 115200. DTR/RTS off avoids reset on connect.
set -euo pipefail
# shellcheck source=serial_env.sh
source "$(dirname "$0")/serial_env.sh"
matrix_resolve_serial_port "${1:-}" || exit 1
PORT="${MATRIX_SERIAL_PORT}"
exec arduino-cli monitor -p "$PORT" --config baudrate=115200,dtr=off,rts=off --timestamp
