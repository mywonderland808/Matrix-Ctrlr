# MATRIX-Ctrlr Manual Regression Checklist

Use this checklist before release after any routing, MIDI, UI edit, or persistence change.

## Preconditions
- Hardware connected for all active Matrix devices (A/B/C/D as used).
- MIDI input source available (keyboard/DAW/controller).
- Device booted normally with known bank/patch state.

## 1) SysEx 7-byte safety and parameter routing
- Send `F0 10 06 04 03 00 F7` and verify global parameters are returned on core out.
- Send `F0 10 06 04 04 00 F7` and verify current edit buffer is returned on core out.
- Send parameter message `F0 10 06 06 <param> <value> F7` and verify only the selected device updates.
- Send malformed/short SysEx (< 4 bytes payload) and verify no crash/reset/unexpected patch changes.

## 2) Program Change channel boundaries
- Send Program Change on channels `MIDI_CHANNEL` through `MIDI_CHANNEL + 3`, verify each targets only device A/B/C/D respectively.
- Send Program Change on `MIDI_CHANNEL + 4`, verify it is ignored safely (no wrong device change, no corruption).
- Verify display updates show the expected selected device and patch.

## 3) CC 94 UnisonDetune safety
- Send CC 94 for each valid device channel (`MIDI_CHANNEL`..`MIDI_CHANNEL+3`) and verify detune value is applied to the matching device only.
- Re-test with fast repeated CC 94 messages and verify no cross-device contamination or instability.
- Send CC 94 on out-of-range channels and verify safe ignore behavior.

## 4) Patch name edit cursor stability
- Enter edit page 2 and move cursor left repeatedly from position 0; verify wrap goes to position 7 cleanly.
- Move cursor right from position 7 and verify wrap returns to position 0.
- Increment/decrement characters at each cursor position and verify only active character changes.
- Confirm no garbage characters, lockups, or cursor jumps.

## 5) Bank request freshness
- Request bank N, then request bank M immediately after.
- Verify request payload changes with bank value each time and returned bank content matches requested bank.

## 6) CFG page encoder behavior
- On CFG/VIB pages, press each edit button and turn encoder.
- Verify only the selected parameter updates and display refresh always occurs.
- Verify no silent early return when valid edit button is selected.

## 7) Signed encoder edge cases
- Exercise transitions around signed boundaries (`0`, `63`, `65`, `127`) with both increment and decrement.
- Verify wrap/step behavior is consistent and no unintended jumps occur.

## 8) Boot and persistence smoke
- Power-cycle after edits and verify last used device/bank/patch and key globals are restored as expected.
- Confirm no unintended EEPROM side effects after repeated edit/save cycles.
