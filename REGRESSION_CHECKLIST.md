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

## 9) Soft keys, PAGE LED, and INC/DEC
- **Hub screens (Cfg configure root, Edit group picker):** five soft-key LEDs off; LCD labels match; PAGE LED off when PAGE does nothing; pressing PAGE does not flash a full LCD clear.
- **Terminal page:** On the last page of a chain, plain PAGE does nothing and the PAGE LED stays **off**. Hold **SHIFT** and the PAGE LED comes on where **SHIFT+PAGE** is available (page back outside Cfg, or Cfg MISC/DUMP shift shortcuts to FORMAT). Release SHIFT and the LED returns to match plain PAGE only.
- **PAGE within a section:** Plain PAGE steps forward until the terminal page; **SHIFT+PAGE** steps back (non-Cfg). Use CFG / EDIT / PATCH / ARP to leave a mode.
- **INC/DEC vs encoder:** On Patch page 1 and Edit page 2/3, +/- act as one encoder step (same code path as the knob). On Filter/Osc/Env/Kbd/Matrix edit pages, +/- nudge the **armed** column like the encoder. Arp **SEQ** page (page 2): +/- remain dedicated to record/play step (not encoder mirror). Cfg **MIDI zone** page (22): +/- change zone only (not mirror). No crash or spurious mode change on pages where +/- is inert.
- **ARMED KEY LED:** After arming a range column (KEY press), the matching KEY1..5 LED stays lit until the mode/page **actually** changes, another KEY replaces focus, or external patch/buffer load clears overlays. No-op PAGE on the last page and no-op SHIFT+PAGE on the first page must **not** clear the arm LED.
- **Remote patch / sysex:** After a full EditBuffer replace (e.g. single patch receive, bank slot receive, EditBuffer sysex, or `Read_Patch_From_BS`), KEY arm/activity overlays clear; soft panel refresh flag requests LCD sync.
- **Non-functional KEY:** On a page where a KEY has no action, its LED must not show momentary activity on press.
- **Shift+PAGE:** Outside Cfg, moves back one soft page; in Cfg MISC/DUMP, Shift+PAGE still reaches hidden FORMAT when applicable.

## 10) External EEPROM format and soft-serial bank/program
- Run a **full external EEPROM format** from CFG when applicable; confirm completion. The format loop calls `writePage` per 64-byte page across all 4 × 24LC512 chips (4 × 512 KB = 2 MB total, ~32 000 pages). Each `writePage` blocks on an I2C ACK-poll; expect **several minutes** for a full format. The main loop is blocked for this entire duration: MIDI clock ticks will be missed and the display will not update until the format completes. Verify the LCD shows a progress indicator and that the device does not appear hung.
- From a DAW, send **Bank Select MSB (CC0)** + **PC** on ports **MIDI4/MIDI5** (devices C/D) and confirm the Matrix selects the intended bank/program on the correct channel offset (`MIDI_CHANNEL+2` / `+3`).
- **Patch SysEx paths:** Request **single patch** (store-to-slot behavior) vs **edit buffer** (transient RAM merge); verify BS/library is updated only when the UX implies a save, not on a plain edit-buffer fetch.

## 11) Temporary LCD message lock
- **Save/store confirmations stay readable:** Trigger temporary messages (Patch page 1 SAV, StoreEditBuffer-related store text, CFG format actions) and verify the text remains visible for the full temporary-message hold interval.
- **No immediate repaint overwrite:** While a temporary message is active, verify DIN/ENC-driven redraw paths do not immediately repaint the normal page (including soft-button handling, device select, bank/program MIDI routing updates, patch scroll poll, and ARP BPM poll).
- **Menu transition exception works:** While a temporary message is active, pressing a real menu key (`PATCH`, `EDIT`, `ARP`, `CFG`) must still switch mode/page immediately and must not revert to the previous mode/page when the hold timeout expires.
- **Clean return after hold:** After the hold interval expires, confirm UI returns to the correct softpanel mode/page and LEDs remain consistent with current state.
