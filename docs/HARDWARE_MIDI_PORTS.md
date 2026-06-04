# Hardware MIDI ports

MATRIX-Ctrlr wiring connects **two bidirectional DIN paths** and **three transmit-only paths**. Firmware must treat **Core** and **Matrix A** as the only Matrix-related **inputs**; **B / C / D** are **outputs only** on this PCB.

## Port map

| UI label | `MATRIX_DEVICE_*` | Arduino instance | UART | Hardware DIN | Firmware `read()` in `loop()` |
|----------|-------------------|------------------|------|--------------|--------------------------------|
| **Core** | (DAW / host) | `MIDI3` | `Serial1` | **IN + OUT** | Yes (`MIDI3.read()`) |
| **A** | `MATRIX_DEVICE_A` | `MIDI1` | `Serial3` | **IN + OUT** | Yes (`MIDI1.read()`) |
| **B** | `MATRIX_DEVICE_B` | `MIDI2` | `Serial2` | **OUT only** | No |
| **C** | `MATRIX_DEVICE_C` | `MIDI4` | SoftSerial TX | **OUT only** | No |
| **D** | `MATRIX_DEVICE_D` | `MIDI5` | SoftSerial TX | **OUT only** | No |

Synth **replies** (edit-buffer GET, single-patch dump, masters capture) can only be received on **port A** or **Core IN**. Requests may still be sent to B/C/D; do not register inbound MIDI callbacks or expect `MIDI2`/`MIDI4`/`MIDI5` RX in software.

## Implications for features

| Feature | Port A | Ports B / C / D | Core IN |
|---------|--------|-----------------|---------|
| Note / CC / PC from keyboard → Matrix | Via zones / router (if wired to Core or A IN) | **TX** to synth only | Yes |
| **PATCH → GET** (edit buffer from synth) | Yes (reply on A IN) | **Not supported** (no RX) | Yes (DAW / tool dumps) |
| **MST capture** (M1000 masters only) | Yes if **DEV** A = 1K (**351** / **355** B reply) | N/A (M6 not supported) | Proxy `04 03` on Core; see [M1000_MASTERS_SYSEX.md](M1000_MASTERS_SYSEX.md) |
| **SND** / live panel / patch send | Yes | Yes | Mirror / store per CFG |

## Code conventions

- `Device_MatrixPortHasMidiIn(device)` — `true` only for `MATRIX_DEVICE_A`.
- `poll_midi_and_internal_clock()` — only `MIDI3.read()` and `MIDI1.read()`.
- `enableMidiCallbacks()` — inbound handlers on **Core** and **Matrix A** only; no SysEx assembly on B/C/D.
- `INTERFACE_SERIAL2` / `4` / `5` — use for **outbound** `send*` / `SendEditBuffer` to those Matrix units.

## Related docs

- Build / upload: [ARDUINO_CLI_SETUP.md](../ARDUINO_CLI_SETUP.md)
- Masters SysEx (351 vs 355, checksum, debug): [M1000_MASTERS_SYSEX.md](M1000_MASTERS_SYSEX.md)
- Manual tests: [REGRESSION_CHECKLIST.md](../REGRESSION_CHECKLIST.md) (§1 SysEx, §15 MST, §16 GET)
- Routing follow-ups: [FOLLOWUP_REFACTORING.md](FOLLOWUP_REFACTORING.md)
