#!/usr/bin/env bash
# USB serial monitor for Matrix Ctrlr debug @ 115200. DTR/RTS off avoids reset on connect.
set -euo pipefail
PORT="${1:-/dev/ttyACM0}"
exec arduino-cli monitor -p "$PORT" --config baudrate=115200,dtr=off,rts=off --timestamp
