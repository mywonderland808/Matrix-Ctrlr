# shellcheck shell=bash
# Resolve MATRIX serial port: env MATRIX_SERIAL_PORT, optional $1, or arduino-cli board list.
# Source from tools/*.sh: source "$(dirname "$0")/serial_env.sh"; matrix_resolve_serial_port "$@"

matrix_resolve_serial_port() {
  if [[ -n "${MATRIX_SERIAL_PORT:-}" ]]; then
    return 0
  fi

  if [[ $# -ge 1 && -n "${1:-}" ]]; then
    MATRIX_SERIAL_PORT="$1"
    return 0
  fi

  if ! command -v arduino-cli >/dev/null 2>&1; then
    echo "ERROR: arduino-cli not in PATH; set MATRIX_SERIAL_PORT or pass a port argument." >&2
    return 1
  fi

  local prefer_cu=0
  if [[ "$(uname -s)" == "Darwin" ]]; then
    prefer_cu=1
  fi

  local line port
  local mega_port="" best_cu="" best_other=""

  while IFS= read -r line; do
    [[ "${line}" =~ ^Port[[:space:]] ]] && continue
    [[ -z "${line// }" ]] && continue
    port="$(echo "${line}" | awk '{print $1}')"
    [[ -z "${port}" || "${port}" == "Port" ]] && continue

    if echo "${line}" | grep -qiE 'mega|arduino.*mega'; then
      case "${port}" in
        /dev/cu.*)
          mega_port="${port}"
          break
          ;;
      esac
      if [[ -z "${mega_port}" ]]; then
        mega_port="${port}"
      fi
    fi

    case "${port}" in
      /dev/cu.*)
        [[ -z "${best_cu}" ]] && best_cu="${port}"
        ;;
      /dev/ttyACM*|/dev/ttyUSB*|/dev/tty.*)
        [[ -z "${best_other}" ]] && best_other="${port}"
        ;;
    esac
  done < <(arduino-cli board list 2>/dev/null | tail -n +2)

  if [[ -n "${mega_port}" ]]; then
    MATRIX_SERIAL_PORT="${mega_port}"
    return 0
  fi
  if [[ "${prefer_cu}" -eq 1 && -n "${best_cu}" ]]; then
    MATRIX_SERIAL_PORT="${best_cu}"
    return 0
  fi
  if [[ -n "${best_other}" ]]; then
    MATRIX_SERIAL_PORT="${best_other}"
    return 0
  fi
  if [[ -n "${best_cu}" ]]; then
    MATRIX_SERIAL_PORT="${best_cu}"
    return 0
  fi

  echo "ERROR: No serial port found. Connect the Mega, run: arduino-cli board list" >&2
  echo "  Or set MATRIX_SERIAL_PORT=/dev/ttyACM0 (Linux) or /dev/cu.usbmodem* (macOS)" >&2
  return 1
}
