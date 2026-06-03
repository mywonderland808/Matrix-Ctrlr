# MATRIX-Ctrlr Manual Regression Checklist

Use this checklist before release after any routing, MIDI, UI edit, or persistence change.

## Preconditions
- Hardware connected for all active Matrix devices (A/B/C/D as used).
- MIDI input source available (keyboard/DAW/controller).
- Device booted normally with known bank/patch state.

## 1) SysEx 7-byte safety and parameter routing
- Send `F0 10 06 04 03 00 F7` on Core IN (port A = M1000): Ctrlr requests masters on **port A**; after 351-byte reply, Core OUT receives RAM snapshot. Port A = M6: no request, no Core OUT. Cold boot: no proactive master OUT until this request or CFG DUMP **Mst**.
- Send `F0 10 06 04 04 00 F7` and verify current edit buffer is returned on core out.
- Send parameter message `F0 10 06 06 <param> <value> F7` and verify only the selected device updates.
- Send malformed/short SysEx (< 4 bytes payload) and verify no crash/reset/unexpected patch changes.

## 2) Program Change channel boundaries
- Send Program Change on channels `MIDI_CHANNEL` through `MIDI_CHANNEL + 3`, verify each targets only device A/B/C/D respectively.
- Send Program Change on `MIDI_CHANNEL + 4`, verify it is ignored safely (no wrong device change, no corruption).
- Verify display updates show the expected selected device and patch.
- On **Patch page 1**, incoming PC on a device channel clears encoder browse preview and row 0 shows the new program (no stuck `tBank`/`tPatch` name).
- Incoming PC calls `Device_ApplyPortContext()` so `device`, `INTERFACE_SERIAL`, and `matrix_model` match the message channel before BS load or Matrix MIDI.
- **Matrix-6:** After PC on an M6 port, confirm remote-edit mode if live panel or M6 SysEx is used (`Device_Select` / `Device_Init` enter remote edit; PC path should match — verify on hardware).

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
- On CFG **MST** pages (11–14), press each edit button and turn encoder.
- Verify only the selected parameter updates and display refresh always occurs.
- Verify no silent early return when valid edit button is selected.

## 7) Signed encoder edge cases
- Exercise transitions around signed boundaries (`0`, `63`, `65`, `127`) with both increment and decrement.
- Verify wrap/step behavior is consistent and no unintended jumps occur.

## 8) Boot and persistence smoke
- Power-cycle after edits and verify last used device/bank/patch, Ctrlr system config (zones, CLK, mirrors), and **M1000 masters** cache (`EEPROM_MATRIX_MASTERS` @500 → `matrixMastersRam` on boot) are restored as expected.
- Confirm no unintended EEPROM side effects after repeated edit/save cycles.
- **Boot recall documentation:** If you change boot patch recall (`Boot.ino` “recall patch config”, `Device_Init`, `PATCH_RecallSlot`, or whether boot sends SysEx to the Matrix), update the comment block in `Boot.ino` to match and re-run the boot smoke items in §10 (“Boot” under local control).
- **Boot UI settle (~1.5 s):** After power-on, row 1 stays PATCH soft keys (no stuck live-panel bar graph); pot moves and live-panel buttons do not paint bars or send live MIDI until `BOOT_UI_READY_MS` expires (DIN handlers gated during settle). **Front-panel LEDs stay off** during settle even though `UpdateDinStates()` may prime layers from the loaded patch; first `LED_Commit` after settle shows patch/mode LEDs. LED chase at boot leaves all LEDs off. **Test mode:** Hold **F1 + F2** before/during early boot (checked after DIN stabilize in `Boot()` and again before patch recall; virgin EEPROM init runs before TestMode); skips patch recall and avoids the patch LED flash. Serial `TestMode()`; banner rows until KEY1 (`KEY1→TESTMODE` / `KEY2+3+4→REBOOT`); after KEY1 row 0 **`--- TEST MODE ---`**, row 1 DIN/pot/encoder feedback (loads `filter_ratio` before ADC — early TestMode used blend 0 and froze pots); **INC** → MIDI IN activity LED (`DOUT_ACTIVITY2`), **DEC** → MIDI OUT (`DOUT_ACTIVITY`); LCD row 1 exit hint `KEY2+3+4 = reboot` (hold **KEY2 + KEY3 + KEY4** together, DIN 8/12/13); **ENC +** = clockwise on the shaft.
- **Boot lazy patch:** Cold boot recalls bank/patch for A–D from int EEPROM but reads bankstick only for last-used device (`PATCH_RecallSlot` + one `Read_Patch_From_BS` for `EEPROM_DEVICE`); other ports load on **Device_Select**. Switching A→B clears encoder browse preview (no stale `t` row). **No** auto ext bankstick FORMAT on boot (use CFG **Shift+Bnk** or USB hostlink). **Int EEPROM auto-Glob:** boot runs `FORMAT_Memory(4)` only when `IntEepromNeedsFactoryInit()` (erased marker + channel bytes); machines with `EEPROM_CORE_MIRROR_MARKER` **0x42**, MIDI channel **1–16**, or legacy zero tail are **not** auto-wiped.
- **Port model (CFG DEV):** `EEPROM_MATRIX_MODEL_A`–`D` @ **0x05**–**0x08**: **0** = Matrix-1000, **1** = Matrix-6 only. Factory **Shift+Glob** defaults all ports to M1000; erased **0xFF** reads as M1000. Set M6 manually per port in CFG DEV.
- **M1000 masters module:** `MatrixMasters_BootInit()` loads int EEPROM **@500** into `matrixMastersRam[]`; **no** master SysEx OUT at boot. `matrixMastersValid` false until a 351-byte dump (port A capture or DAW proxy). Core IN `F0 10 06 04 03` → `MatrixMasters_HandleDawRequest()` (request on port A; Core OUT only after 351). `MatrixMasters_PollCapture()` in `loop()` (both MIDI poll passes). Do not confuse with CFG **GLB** (Ctrlr `MIDI_CHANNEL`, zones, CLK). **CONFIGURE hub:** `MST GLB DEV DMP SYS` — **MST** requires port A = M1000; **SYS** (KEY5) → format entry screen (KEY1 still opens **EEPROM OPERATIONS**; destructive keys need Shift). **DUMP KEY4 (Mst):** valid → all M1000 UARTs; invalid → first **KEY4** shows `Masters not captured` / `KEY4 -> Init MST @A`; second **KEY4** (no Shift) sends factory masters template to port A only (never Core).

## 9) Soft keys, PAGE LED, and INC/DEC
- **LCD vs keys (hardware):** On the 20-character bottom row of text, KEY1 sits under digit **1**, KEY2 under **6**, KEY3 under **10**, KEY4 under **14**, KEY5 under **18** (1-based column from the left). Firmware: **LCD_SOFTKEY_COL1**..**LCD_SOFTKEY_COL5** in `ui_cfg.h` (0-based: 0, 5, 9, 13, 17); use the **same** columns for row-0 headers and row-1 values so text lines up under each key when refactoring menus.
- **Hub screens (Cfg configure root, Edit group picker):** five soft-key LEDs off; LCD labels match; PAGE LED off when PAGE does nothing; pressing PAGE does not flash a full LCD clear.
- **Terminal page:** On the last page of a chain, plain PAGE does nothing and the PAGE LED stays **off**. Hold **SHIFT** and the PAGE LED comes on where **SHIFT+PAGE** is available (page back outside Cfg, or Cfg MISC/DUMP shift shortcuts to FORMAT). Release SHIFT and the LED returns to match plain PAGE only.
- **PAGE within a section:** Plain PAGE steps forward until the terminal page; **SHIFT+PAGE** steps back (non-Cfg). Use CFG / EDIT / PATCH / ARP to leave a mode.
- **INC/DEC vs encoder:** On Patch page 1 and Edit page 2/3, +/- act as one encoder step (same code path as the knob). On Filter/Osc/Env/Kbd/Matrix edit pages, +/- nudge the **armed** column like the encoder. Arp **SEQ** page (page 2): +/- remain dedicated to record/play step (not encoder mirror). Cfg **GLB → CLK/ZONE** (SOFT_PAGE24): +/- step **SYSCLK** wrapping (same as KEY1 stepping). Cfg **GLB zone** page (SOFT_PAGE22): +/- change zone only (not SYSCLK). No crash or spurious mode change on pages where +/- is inert.
- **ARMED KEY LED:** After arming a range column (KEY press), the matching KEY1..5 LED stays lit until the mode/page **actually** changes, another KEY replaces focus, or external patch/buffer load clears overlays. No-op PAGE on the last page and no-op SHIFT+PAGE on the first page must **not** clear the arm LED.
- **Remote patch / sysex:** After a full EditBuffer replace (e.g. single patch receive, bank slot receive, EditBuffer sysex, or `Read_Patch_From_BS`), KEY arm/activity overlays clear; soft panel refresh flag requests LCD sync.
- **Non-functional KEY:** On a page where a KEY has no action, its LED must not show momentary activity on press.
- **Shift+PAGE:** Outside Cfg, moves back one soft page; in Cfg MISC/DUMP, Shift+PAGE still reaches hidden FORMAT when applicable.

## 10) Local control, Core mirror, boot RAM load, incoming bank/PC
### Semantics (three separate policies)
- **`localControl` (CFG → GLB page 1, KEY2 → column LOC):** Gates **menu / Patch soft-UI** pushes to the **Matrix DIN port** (SND/SBUF/RST/Inc-Dec bank+program via `UI_Patch_SendSelectedToMatrix`), not live-panel pots. It does **not** gate **Core OUT** mirroring.
- **Core mirror (`EEPROM_CORE_MIRROR`, CFG GLB page 1 → KEY4 KEY5 → columns ECC / P2D):**
  - **`ECC` (KEY4):** `CORE_MIRROR_INCOMING_CC` — echo **inbound** CC on device channels toward **Core OUT** when the message is **not** handled by the `mThru_XCc` (CC→SysEx) path.
  - **`P2D` (KEY5):** `CORE_MIRROR_PATCH_NAV` — **P**rogram/**p**atch navigation mirror: Patch page **INC/DEC / encoder** or related UI sends bank+program (`MIDI_SendPatchNumber`) on Core OUT when enabled.
- **`mThru_XCc`:** Incoming CC→voice SysEx translator + RAM update; **orthogonal** to the two mirror bits (see checklist notes when both apply).

### Regression steps
- **Boot:** After power cycle, Matrix sound must **not** auto-receive a full **SendEditBuffer** from the recalled library slot; Ctrlr **RAM + LCD** should reflect the last BS slot. Sync hardware with **SND** or from the DAW.
- **Incoming Program Change (Core IN), `localControl` ON:** BS load + `SendEditBuffer` to the **Matrix port** for the message’s channel/device; bank must follow **per-channel** Bank Select (CC0/CC32) into `uBank[device]`, not the panel’s selected device only.
- **Incoming Program Change, `localControl` OFF:** Matrix receives **MIDI Bank + Program Change** on the matching UART, then a **GET current edit buffer** SysEx is issued; Ctrlr RAM/name update when the dump returns. Watch for **short display mismatch** until SysEx completes.
- **Bank Select on Core IN:** Send CC0/CC32 on each device channel (`MIDI_CHANNEL` … `+3`) and confirm **`uBank`** for **that** device updates (not only the currently selected Matrix in the UI).
- **CFG GLB chain (SOFT_PAGE2 → 24 → 22 → 3; PAGE forward, SHIFT+PAGE back):** **KEY1** on page 1 arms **Ctrlr base MIDI channel** (`MIDI_CHANNEL`); `EEPROM_MIDI_CHANNEL` updates on **PAGE** to CLK/split, **CFG** hub, or leaving CFG. **KEY2–KEY5** (**LOC**, **XCC**, mirrors **ECC** / **P2D**) **EEPROM** immediately. **Page 24:** **CLK** / **ZOn**; `systmClock` on **PAGE** / **Shift+PAGE** / exit; **zActive** on toggle. **Page 22:** zones **Lo Hi rC tC Tr**; **ZONE_Save** on **Shift+PAGE**, **PAGE** to MISC, hub, or exit. **Page 3 (GLB 4/4):** **AdF** / **Enc** (`filter_ratio`, `encoder_inverted`); **PAGE** returns to CONFIGURE hub.
- **CFG MST chain (SOFT_PAGE11 → 12 → 13 → 14 → hub):** Edits `matrixMastersRam[]` only. Encoder/toggle changes call **`MatrixMasters_CommitEdits(false)`** (EEPROM + quiet SysEx to **port A** only, not Core; no per-tick `Dumping Master` LCD). **Cap** (KEY5) on pages 11/13/14 re-requests masters from port A. **Page 13:** **Ch Om Ctl Pch** (indices 11–14; channel LCD 1..16). **Page 14:** pedal/lever CC# **P1 P2 L1 L2**. **Snd** on page 12 = **`CommitEdits(true)`** (`Masters -> port A` on row 1). Flush on CFG exit via **`UI_Cfg_FlushOnExitCfg`** for pages 11–14. Port A = M6 → hub **MST** shows `No M1000 on port A`.
- **DAW feedback:** If Core OUT is wired back to Core IN, mirrored traffic can **loop**; use host filtering or separate virtual ports if needed.

### Optional / deferred
- Full audit: every **non–live-panel** `SendEditBuffer` / bank dump from soft UI behind a single helper (`SoftUiMatrixOutputAllowed`) — not required for this release; document any new call sites when adding features.

## 11) External EEPROM format and soft-serial bank/program
- **CFG FORMAT (SOFT_PAGE51):** Reach **EEPROM OPERATIONS** via CFG hub → **KEY1** (hidden FORMAT). Row 1 legend: `Ext Int Bnk Fac Glob`. Every destructive action requires **Shift** held when pressing the key (otherwise row 1 shows `Shift+KEYn=format`).
  - **Shift+KEY1 (Ext):** Erases all four bankstick EEPROMs (`0xFF`). Row 0 `Erase bankstick`, row 1 `4 chips, 0xFF fill` then `Page NNN`; then `Bankstick erased` / `Rebooting` (~1.8 s) and **software reboot**.
  - **Shift+KEY2 (Int):** Erases internal EEPROM (`0xFF`). Row 1 `All addrs -> 0xFF`, progress `Addr n`; then `Int EEPROM erased` / `Rebooting` and reboot.
  - **Shift+KEY3 (Bnk):** Inits tones on mem_0/mem_2, then **BNKx:yz** labels/metadata on banks **0–9** (no reboot). Phases: `Init tones 0-9`, `Init bank labels` / `BNKx:yz per bank`; ends `Init banks 0 to 9` / `Tone + metadata OK` (~1.8 s).
  - **Shift+KEY4 (Fac):** Row 0 `Init factory names`, row 1 `Banks 0-1 then ROM`; ROM catalog names on banks **2–9** only. Ends `Factory names done` / `Tones unchanged`.
  - **Shift+KEY5 (Glob):** Row 0 stays `Init Globals+Masters`; row 1 phases `Sys config 0-47`, `Clear config gap`, `Master params` (`defaultMatrixMasters[]` → **`EEPROM_MATRIX_MASTERS`** @500..671), `Clear EEPROM tail` (with `Addr n` during writes). Ends `Globals+Masters OK` / `Rebooting` and reboot; next boot **`MatrixMasters_BootInit()`** reloads masters into RAM.
- Run a **full external EEPROM format** (Shift+KEY1) when applicable; confirm completion. The format loop calls `writePage` per 64-byte page across all 4 × 24LC512 chips (4 × 512 KB = 2 MB total, ~32 000 pages). Each `writePage` blocks on an I2C ACK-poll; expect **several minutes** for a full erase. The main loop is blocked for this entire duration: MIDI clock ticks will be missed; the LCD must show page progress and must not appear hung.
- From a DAW, send **Bank Select MSB (CC0)** + **PC** on ports **MIDI4/MIDI5** (devices C/D) and confirm the Matrix selects the intended bank/program on the correct channel offset (`MIDI_CHANNEL+2` / `+3`).
- **Patch SysEx paths:** Request **single patch** (store-to-slot behavior) vs **edit buffer** (transient RAM merge); verify BS/library is updated only when the UX implies a save, not on a plain edit-buffer fetch.

## 12) Temporary LCD message lock
- **Save/store confirmations stay readable:** Trigger temporary messages (Patch page 1 SAV, StoreEditBuffer-related store text, CFG format actions) and verify the text remains visible for the full temporary-message hold interval.
- **No immediate repaint overwrite:** While a temporary message is active, verify DIN/ENC-driven redraw paths do not immediately repaint the normal page (including soft-button handling, device select, bank/program MIDI routing updates, patch scroll poll, and ARP BPM poll).
- **Menu transition exception works:** While a temporary message is active, pressing a real menu key (`PATCH`, `EDIT`, `ARP`, `CFG`) must still switch mode/page immediately and must not revert to the previous mode/page when the hold timeout expires.
- **Clean return after hold:** After the hold interval expires, confirm UI returns to the correct softpanel mode/page and LEDs remain consistent with current state.

## 13) ARP / SEQ (clock, gate, presets, routing)
- **ARP gate 0:** With gate length **0**, notes sustain for the full arp subdivision then release at the boundary (no immediate NoteOff on the same tick as NoteOn).
- **ARP groove vs gate 0:** With gate **0**, groove must remain adjustable (no underflow clamp that forces gate back to 1).
- **SEQ page LN column:** Idle and play both show the effective loop length (**seqLength** fallbacks match playback: unset → param 19 → 32).
- **SEQ NOTE while playing:** With trigger held, NOTE shows **transposed/sounding** pitch (`seqLastSoundingNote`); rests stay **Rst**; without active sounding note, ties/stored step labels behave as before.
- **SEQ preset encoder (ARP page 4, SEQ column):** Value **0** reloads **patch snapshot** (`sequenceOrig`, length from `ArpParametersOrig[19]`). Values **1–10** load factory rows flash **[0..9]**. Old bankstick pages without layout marker **0x2E** at aux byte **126** remap legacy stored values once on load (**10→0**, **0..9→1..10**); re-save patch to stamp marker. Verify snapshot recall after loading a factory demo without re-reading BS.
- **MOD split mode (ARP page 4, KEY1):** Cycles **AxS** (default) → **A/S** → **S/A**. **AxS** = full keybed with **ARP xor SEQ** (turning on REC/PLAY clears ARP routing; turning on ARP routing clears REC/PLAY; patch load resolves both-on to SEQ). **A/S** and **S/A** keep split geometry (SEQ zone + ARP zone). SPLT shows **---** in **AxS**. Bankstick byte **127** marker **0x2F** remaps legacy MOD values on load; re-save to stamp.
- **Bank stick write path:** `Write_Bank_To_BS` must persist **ArpParametersOrig** and **sequenceOrig** together with **EditBufferOrig** (same backing store as `PATCH_Store` page 2). After an operation that uses `Write_Bank_To_BS`, recall the slot and confirm ARP/SEQ data matches what was in RAM.
- **Multi-device ARP/SEQ:** With Matrix **B** (or C/D) selected, load patch, arm SEQ play + latch, confirm notes and clock-driven output go to that device's MIDI port (not hardcoded A).
- **SEQ latch off stops playback:** Shift+F2 latch off, or CC64 pedal up while SEQ play armed, must stop the running sequence (`ui_seqPlay` may stay armed).
- **ARP hold / SEQ latch shortcuts:** F1 = ACT (F1 LED steady); Shift+F1 = hold (F1 blink; ACT stays on when hold off). F2 = PLAY (F2 steady); Shift+F2 = latch (F2 blink). Same on Patch page. No Arp page 3 KEY5 / LCD HLD or SEQ `togl`.
- **CC64 sustain:** With ACT on, pedal routes like hold; pedal up releases latched ARP notes. With SEQ play (not REC), pedal routes like latch; pedal up stops sequence. CC64 does **not** change F1/F2 LED blink (only Shift+F1/F2 flags do). In A/S or S/A split, both zones may respond on one pedal.
- **Device switch:** Edit ARP/SEQ on A, switch to B and back without save — prior device's in-RAM edits persist via store-before-switch on matrix keys.
- **Patch browse (encoder):** On Patch page 1, encoder scroll updates row 0 only (`tBank`/`tPatch` + bankstick or ALT factory name); EditBuffer/arp/seq unchanged. After ~5 s idle, row 0 reverts to loaded `uBank`/`uPatch`. **ENC click** commits browse into RAM (`Read_Patch_From_BS`) and Matrix program select. **INC/DEC** still load immediately (same as before). **Device switch** (MATRIX A–D) or **MIDI Program Change** (§2) must clear browse timers and sync row 0 to the loaded slot.
- **Patch names (M1000):** Banks **0–1** show **BNKx: yz** when bankstick metadata is blank; **ROM banks 2–9** scroll shows bankstick by default, **ALT** toggles factory **PatchNames_ROM** catalog without writing bankstick.
- **Full bank SysEx dump:** After receiving all 100 patches, each slot’s **8-byte name** from the dump must remain on bankstick (no end-of-bank overwrite with generic BNK names).
- **FORMAT Bnk (case 3):** Default tones on mem_0/mem_2; metadata pages initialize as **BNKx: yz** per bank (not one shared OBERHEIM label on every page).
- **Edit PAGE3 STORE:** Storing to Matrix RAM bank **0–1** also updates controller bankstick for that slot (tone + metadata).

## 14) Hostlink factory USB import (banks 2–9)
- **Preconditions:** Firmware with `hostlink.ino` linked; USB @ 115200; **close serial monitor** (port exclusive); wait for `End of Boot.` after plug-in. Tool: `tools/import_patchfactory_serial.py` (helpers in `tools/serial_port.py`).
- **Default load:** `python3 tools/import_patchfactory_serial.py` (auto-detect USB port; or `--port /dev/ttyACM0` on Linux, `/dev/cu.usbmodem*` on macOS) — no Shift+Bnk required. Each **VOICE** packet writes factory tone + name + default Ctrlr metadata (arp, seq, markers **0x2E** / **0x2F**). Tool default **12 s** per-patch ACK timeout (two `writePage` per patch); use `--start-bank` / `--start-patch` to resume after a timeout.
- **BEGIN screen:** Row 0 `USB factory import`, row 1 `Waiting for host`.
- **Full run:** 800 patches ACK; LCD row 0 `Import BN / PNN NN%` (or `Import complete 100%`), row 1 **full-width** progress bar (20 columns); no RST/SAV flash mid-run; serial first line after **END** is `OK` (not `send_start`); then `Factory import done` / `Banks 2-9 on stick` for the usual temp-message interval (~1.8 s) before patch UI returns.
- **Cancel:** Ctrl+C or tool failure sends **CANCEL** (`0x12`); LCD `Import cancelled` / `Ready for use`, then normal panel; resume with `--start-bank` / `--start-patch`.
- **Validation:** Packet to bank **1** during import → `ERR bank`, no bankstick change.
- **`--tone-only`:** Updates mem_0/2 only; mem_1/3 names and metadata unchanged (re-import tones after Fac names if needed).
- **Optional FORMAT:** Shift+Bnk / Shift+Fac — see §11; not required before first USB import.
- **Idle after END:** Hostlink passive until next BEGIN; playing/MIDI unaffected (USB unplugged or port closed).

## 15) M1000 masters vs Ctrlr globals (MST / GLB)

Reference for terminology, EEPROM layout, and UI routing. Operational steps are also in §1, §8, §10, and §11.

### Terminology

| Term | Meaning |
|------|---------|
| **Masters** | Matrix-1000 172-byte block (SysEx `F0 10 06 03 …`, 351-byte packed dump). RAM: `matrixMastersRam[]`; int EEPROM **`EEPROM_MATRIX_MASTERS`** @ **500** (172 bytes). |
| **Globals (GLB)** | Ctrlr-only settings: `MIDI_CHANNEL`, zones, `systmClock`, `filter_ratio`, mirror flags, `localControl`, `mThru_XCc`, etc. **Not** the M1000 master block. |

Do not label M1000 vibrato / MIDI / pedal bytes as “globals” in LCD or docs — use **MST** or **masters**.

### Port A (masters hub)

- **`MATRIX_DEVICE_A`** / **`INTERFACE_SERIAL1`**: only port used for **capture**, **MST** encoder commits, invalid **DUMP Mst** template, and DAW master-request proxy.
- **`matrix_model_A == MATRIX_6`**: no MST menu (`MatrixMasters_CanAccessMenu()` false); CONFIGURE **MST** shows `No M1000 on port A`.
- Ports **B/C/D**: patches and ARP/SEQ; masters pushed only via **DUMP → Mst** (all configured M1000 UARTs) or manual workflow on A.

### Valid flag and capture

| State | Meaning |
|-------|---------|
| `matrixMastersValid == false` | RAM may be EEPROM cache from boot or edits; not confirmed by a recent 351-byte dump from port A. |
| `matrixMastersValid == true` | Last 351 import stored RAM + EEPROM; safe for **DUMP Mst** fan-out to all M1000 ports. |

| Action | Behavior |
|--------|----------|
| Boot | `MatrixMasters_BootInit()`: load @500 → RAM, **valid = false**, **no** master SysEx OUT. |
| CONFIGURE **MST** | If valid, enter page 11; else `RequestCaptureOnPortA()` (`Reading masters…`, **3 s** timeout). |
| **Cap** (MST pages 11 / 13 / 14 KEY5) | Re-request masters from port A. |
| Timeout | Row 1: `No Masters received`; DAW proxy cleared. |
| DAW Core IN `F0 10 06 04 03` | `MatrixMasters_HandleDawRequest()` → capture on A; Core OUT **only** after 351 if `matrixMastersDawProxyPending`. |

`MatrixMasters_PollCapture()` runs after **both** `poll_midi_and_internal_clock()` passes in `loop()`.

### CFG UI map

| Hub key | Chain | Notes |
|---------|-------|--------|
| **MST** | `SOFT_PAGE11 → 12 → 13 → 14` → hub | Vibrato; **Ch Om Ctl Pch** (RAM `[11..14]`, Ch LCD 1–16); **P1 P2 L1 L2** CC#; **Cap** / **Snd** (page 12). |
| **GLB** | `SOFT_PAGE2 → 24 → 22 → 3` → hub | Ctrlr **CH** = `MIDI_CHANNEL` (≠ MST **Ch** in `matrixMastersRam[11]`). |
| **DEV** | `SOFT_PAGE4` | Per-port M6/M1000; A→M6 calls `MatrixMasters_Invalidate()`. |
| **DMP** | `SOFT_PAGE5` | **Mst** = KEY4 only (not KEY5). |

Encoder/toggle on MST: `MatrixMasters_CommitEdits(false)` — EEPROM + quiet SysEx to port A. **Snd**: `CommitEdits(true)` → `Masters -> port A` on row 1.

### DUMP, FORMAT, invalidate

| Action | Behavior |
|--------|----------|
| **DUMP Mst** (valid) | `MatrixMasters_SyncToAllMatrix1000Ports()` — M1000 UARTs only; status LCD on port A send. |
| **DUMP Mst** (invalid) | `MatrixMasters_ApplyTemplateToPortA()` — factory `defaultMatrixMasters[]` → RAM/EEPROM, valid cleared, template to **port A only**. **Never Core.** |
| **Shift+Glob** | `defaultMatrixMasters[]` → @500, `LoadFromEeprom()`, `Invalidate()`; no auto-send. |
| **Shift+Int** | `FORMAT_Memory(2)` → `Invalidate()`. |

**Invalidate** (`matrixMastersValid = false`): boot, DEV A→M6, FORMAT Int/Glob, after template-to-A.

Send path uses **RAM only** (no EEPROM re-read on `MatrixMasters_SendToInterface`).

### API (`matrix_masters.h` / `matrix_masters.ino`)

`BootInit`, `InitFromDefaults`, `Invalidate`, `Load/StoreFromEeprom`, `IsValid`, `CanAccessMenu`, `TryEnterFromCfgHub`, `RequestCaptureOnPortA`, `PollCapture`, `HandleDawRequest`, `ValidatePackedSysex`, `TryImportPackedSysex`, `CancelPending`, `OnImported`, `CommitEdits`, `SendToPortA`, `SyncToAllMatrix1000Ports`, `ApplyTemplateToPortA`.

### Hardware regression (masters-focused)

| Test | Expected |
|------|----------|
| Boot | EEPROM loaded; no master OUT; valid false |
| **MST**, 1K replies | Page 11; edits commit to A |
| **MST**, timeout | `No Masters received` |
| **MST**, A = M6 | `No M1000 on port A`, stay on hub |
| Re-enter **MST**, valid | Page 11, no capture |
| **DUMP Mst** valid / invalid | All 1K / port-A template only |
| **Shift+Glob** | EEPROM + RAM; valid cleared |
| DAW `04 03` | Proxy + Core OUT after 351; blocked if A = M6 |
| **DEV** A→M6 | valid cleared |
| **GLB** | No capture; PAGE chain 2→24→22→3 |
