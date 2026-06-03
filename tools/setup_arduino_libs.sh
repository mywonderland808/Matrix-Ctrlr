# shellcheck shell=bash
# Shared Arduino CLI bootstrap for MATRIX-Ctrlr (sourced by setup.sh / setup_arduino_cli.sh).

arduino_prepend_path_hints() {
  local dir
  for dir in /opt/local/bin /usr/local/bin; do
    if [[ -d "${dir}" ]]; then
      case ":${PATH}:" in
        *:"${dir}":*) ;;
        *) PATH="${dir}:${PATH}" ;;
      esac
    fi
  done
  export PATH
}

arduino_ensure_sketch_layout() {
  local sketch_name
  sketch_name="$(basename "${REPO_DIR}")"
  if [[ ! -f "${REPO_DIR}/${sketch_name}.ino" ]]; then
    echo "ERROR: Arduino sketch rule requires ${sketch_name}.ino in folder '${sketch_name}'."
    echo "  Current directory: ${REPO_DIR}"
    echo "  Clone with: git clone <url> Matrix_Ctrlr"
    exit 1
  fi
}

# Match arduino-cli defaults (directories.user / directories.data), not legacy IDE paths.
arduino_resolve_user_dir() {
  local user_dir=""
  if command -v arduino-cli >/dev/null 2>&1; then
    user_dir="$(arduino-cli config get directories.user 2>/dev/null || true)"
  fi
  if [[ -z "${user_dir}" ]]; then
    case "$(uname -s)" in
      Darwin) user_dir="${HOME}/Documents/Arduino" ;;
      *) user_dir="${HOME}/Arduino" ;;
    esac
  fi
  printf '%s' "${user_dir}"
}

arduino_resolve_data_dir() {
  local data_dir=""
  if command -v arduino-cli >/dev/null 2>&1; then
    data_dir="$(arduino-cli config get directories.data 2>/dev/null || true)"
  fi
  if [[ -z "${data_dir}" ]]; then
    case "$(uname -s)" in
      Darwin) data_dir="${HOME}/Library/Arduino15" ;;
      MINGW*|MSYS*|CYGWIN*) data_dir="${HOME}/AppData/Local/Arduino15" ;;
      *) data_dir="${HOME}/.arduino15" ;;
    esac
  fi
  printf '%s' "${data_dir}"
}

arduino_user_libraries_dir() {
  printf '%s/libraries' "$(arduino_resolve_user_dir)"
}

arduino_install_cores_and_libs() {
  if ! command -v arduino-cli >/dev/null 2>&1; then
    echo "ERROR: arduino-cli is not installed or not in PATH."
    exit 1
  fi
  if ! command -v git >/dev/null 2>&1; then
    echo "ERROR: git is not installed or not in PATH."
    echo "See: ${REPO_DIR}/tools/HOST_PACKAGES.md"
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

  local lib_dir
  lib_dir="$(arduino_user_libraries_dir)"
  mkdir -p "${lib_dir}"

  echo "==> Installing custom EEPROM24LC256_512 library from GitHub"
  echo "    Target: ${lib_dir}/EEPROM24LC256_512"
  local tmp_dir
  tmp_dir="$(mktemp -d)"
  git clone --depth 1 "https://github.com/mikeneiderhauser/I2C-EEPROM-Arduino.git" "${tmp_dir}/I2C-EEPROM-Arduino"
  rm -rf "${lib_dir}/EEPROM24LC256_512"
  cp -R "${tmp_dir}/I2C-EEPROM-Arduino/EEPROM24LC256_512" "${lib_dir}/EEPROM24LC256_512"
  rm -rf "${tmp_dir}"
}

arduino_ensure_srio() {
  local lib_dir
  lib_dir="$(arduino_user_libraries_dir)"
  if [[ ! -f "${lib_dir}/SRIO_mxctr/SRIO_mxctr.h" ]]; then
    echo "ERROR: ${lib_dir}/SRIO_mxctr/SRIO_mxctr.h not found."
    echo "Place the custom Alpes Machines SRIO_mxctr library at:"
    echo "  ${lib_dir}/SRIO_mxctr/"
    echo "(arduino-cli user libraries dir: $(arduino_resolve_user_dir))"
    exit 1
  fi
}

arduino_ensure_serial_rx_buffer() {
  local avr_root
  avr_root="$(arduino_resolve_data_dir)/packages/arduino/hardware/avr"
  local flag='build.extra_flags=-DSERIAL_RX_BUFFER_SIZE=256'

  if [[ ! -d "${avr_root}" ]]; then
    echo "WARN: AVR core directory missing; run core install first."
    return 0
  fi

  local ver
  ver="$(ls -1 "${avr_root}" 2>/dev/null | sort -V | tail -1)"
  if [[ -z "${ver}" ]]; then
    echo "WARN: No AVR core version folder under ${avr_root}"
    return 0
  fi

  local platform_local="${avr_root}/${ver}/platform.local.txt"
  if [[ -f "${platform_local}" ]] && grep -q 'SERIAL_RX_BUFFER_SIZE=256' "${platform_local}"; then
    echo "==> platform.local.txt already sets SERIAL_RX_BUFFER_SIZE (${platform_local})"
    return 0
  fi

  echo "==> Writing ${platform_local}"
  if [[ -f "${platform_local}" ]]; then
    printf '\n%s\n' "${flag}" >> "${platform_local}"
  else
    printf '%s\n' "${flag}" > "${platform_local}"
  fi
}

arduino_run_compile() {
  local -a compile_args=()
  if [[ "${DO_CLEAN}" -eq 1 ]]; then
    compile_args+=(--clean)
  fi
  echo "==> Compiling sketch"
  arduino-cli compile "${compile_args[@]}" --fqbn "${FQBN}" "${SKETCH_DIR}"
  echo "Compile OK."
}
