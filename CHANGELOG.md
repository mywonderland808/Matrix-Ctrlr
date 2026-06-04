# Changelog

Firmware branch: `chore/mega-compat-and-bugfix-split`  
Compared to: `Matrix-Ctrlr-1.42` (88 commits)

This release focuses on safer boot and storage, clearer CONFIGURE menus, Matrix-1000 **masters** handling, panel usability, factory test mode, and ARP/sequencer improvements. Build targets Arduino Mega (see [docs/ARDUINO_CLI_SETUP.md](docs/ARDUINO_CLI_SETUP.md)).

---

## For users (what you will notice)

### Fixed

- **Settings less likely to be wiped on boot** — Auto factory-init of internal EEPROM runs only on clearly blank hardware, not on every partial or legacy layout.
- **Faster panel after power-on** — Live panel bar graphs and pot MIDI stay quiet for about 1.5 seconds while the rest of the UI comes up; front-panel LEDs stay off until settle completes.
- **Patch browsing** — Scrolling bank/program on the PATCH page previews names without sending MIDI to the synth until you use SND or related actions; row 0 stays correct when temporary status text is on row 1.
- **Program Change from MIDI** — Incoming program changes on each Matrix port update the correct UART and device context (including Matrix-6 vs 1000 selection).
- **Soft keys and LEDs** — Menu navigation, PAGE/SHIFT+PAGE, and “armed” column LEDs behave more consistently across EDIT, FILTER, and CONFIGURE pages.
- **ARP / sequencer** — Legato and gate timing fixes, clearer loop display, demo patterns on presets 8–9, more reliable bank storage for sequence data, and corrected hold-key tracking (re-pressing a held note no longer delays new-chord replacement).
- **Chord memory** — Switching chord memory slots or turning chord memory off while keys are held no longer leaves stale notes playing.
- **Factory hardware test** — Hold **F1 + F2** during early boot for a dedicated test screen (keys, LEDs, pots, encoder) before normal operation.
- **I2C recovery** — Bankstick and host traffic use a Wire timeout so a stuck bus is less likely to freeze the controller forever.

### New

- **CONFIGURE menu rework**
  - **MST** — Edit Matrix-1000 master parameters (vibrato, MIDI, pedals, etc.) for the synth on **port A**; changes can be sent to port A when captured.
  - **GLB** — Controller globals (MIDI channel, local control, mirrors, clock, zones, ADC filter, encoder direction) separated from synth masters.
  - **DEV** — Per-port Matrix-1000 vs Matrix-6 model.
  - **DMP** — Dump masters to all connected Matrix-1000 units, with a **two-step** confirm if masters were never read from the synth.
  - **SYS** — Entry to EEPROM format / maintenance screens (destructive actions still require Shift where documented).
- **Masters at boot** — Stored masters load from EEPROM into memory only; they are **not** automatically sent to all synths at power-on. Use CONFIGURE capture, DMP, or a DAW request when you need them on the wire.
- **ARP up to 10 simultaneous notes** — note stack raised from 8 to 10; all octave and repeat multiplier settings work correctly at the new limit.
- **Patch names** — ALT view can show ROM/catalog names when patch RAM matches the displayed bankstick slot; factory banks 2–9 rebuilt from reference SysEx.
- **USB factory import** (tools + hostlink) — Banks 2–9 can be loaded over USB serial from a host script when building or servicing units.

### Changed behavior

- **Cold boot patch recall** — Only the last-used Matrix port’s patch is read from bankstick immediately; other ports load when you select them (faster boot, less I2C traffic).
- **No automatic external EEPROM format on boot** — Use CONFIGURE or USB tools if banksticks need formatting.
- **Masters terminology** — “Global parameters” in old code now means **M1000 masters** (MST) vs **controller globals** (GLB); menus and docs follow that split.
- **Matrix-6 masters** — **MST** / capture / **DUMP → Mst** are **Matrix-1000 only** (port A must be 1K in **DEV**). Matrix-6 global dumps (~477 B) were never imported. Older firmware (~1.42) still called `SendGlobalParameters()` at boot on **every** Matrix port (including A): it always sent the stored **172-byte M1000** image as a **351-byte** SysEx (`03 03`), with **no** per-port model check and **no** M6-native format despite comments in source. That boot push is removed; use **MST → GET** / **DMP** on 1K units. Detail: [docs/M1000_MASTERS_SYSEX.md](docs/M1000_MASTERS_SYSEX.md#matrix-6-not-supported).
- **Boot UI settle** — Reduced from 3 s to 1.5 s; pots and live panel still gated during settle.

### Upgrade / first boot notes

- After update, **check CONFIGURE → DMP** if you rely on master settings on multiple Matrix-1000s: capture or init masters on port A before a full dump.
- **Matrix-6 on port A:** **MST** is unavailable (set **DEV** or use a 1K on A for masters). Pre-MST firmware pushed a **M1000-format** global SysEx to the M6 at boot; that automatic push is gone.
- If internal EEPROM was already configured, your MIDI channel, zones, and mirrors should be preserved; truly blank boards still get a one-time global init.
- For factory or repair benches, use **F1 + F2** test mode and [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) before shipping.

---

## Technical appendix

### MIDI / SysEx

| Item | Detail |
|------|--------|
| Masters request (DAW → Core IN) | `F0 10 06 04 03 00 F7` — controller requests master block from **port A** (M1000 only); reply **351** or **355** B; Core OUT after capture. See [docs/M1000_MASTERS_SYSEX.md](docs/M1000_MASTERS_SYSEX.md) |
| Masters dump (packed) | Command `03 03`, 351 or 355 bytes wire; 172-byte RAM; M1000 only — not Matrix-6 (~477 B). See [docs/M1000_MASTERS_SYSEX.md](docs/M1000_MASTERS_SYSEX.md#matrix-6-not-supported) |
| Edit buffer / voice | Unchanged 7-byte and edit-buffer rules; see checklist §1 |
| Program Change | Channels `MIDI_CHANNEL` … `MIDI_CHANNEL+3` → devices A–D; `Device_ApplyPortContext()` applied in `HandleProgramChange` |

### CONFIGURE menu map

| Hub key | Label | Role |
|---------|-------|------|
| KEY1 | MST | Pages 11–14; requires port A = Matrix-1000; may auto-request capture |
| KEY2 | GLB | Chain 2 → 24 (CLK/ZONE) → 22 (zones) → 3 (AdF/Enc) |
| KEY3 | DEV | Per-port model M1000 / M6 |
| KEY4 | DMP | Dump masters (valid → all 1K UARTs; invalid → two-tap template to A only) |
| KEY5 | SYS | Format / EEPROM operations entry |

Port **A** is the masters capture, edit, and single-port init hub (`MATRIX_DEVICE_A`).

### EEPROM / persistence

| Address / item | Purpose |
|----------------|---------|
| `EEPROM_MATRIX_MASTERS` @ 500 | 172-byte M1000 master block cache |
| `IntEepromNeedsFactoryInit()` | Boot `FORMAT_Memory(4)` only when marker/channel/tail indicate virgin or explicit legacy zero layout |
| Core mirror | `EEPROM_CORE_MIRROR` — ECC / P2D bits independent of `localControl` |
| Lazy patch | `EEPROM_DEVICE` slot recalled from bankstick at boot; others on `Device_Select` |

### Factory test mode

- Enter: **F1 + F2** held during early boot (see `DIN_TestModeKeysHeld`, `TestMode()`).
- Banner until **KEY1**; exit/reboot **KEY2 + KEY3 + KEY4** together.
- Loads `filter_ratio` before ADC so pots respond; suppresses normal patch recall and routing while active.

### Build / tooling

- `./setup.sh --compile` — host-tool checks, Arduino cores/libs, `platform.local.txt`, optional compile
- `arduino-cli compile --fqbn arduino:avr:mega` from repo root (`Matrix_Ctrlr/`)
- Scripts under `tools/` for PatchFactory SysEx import, audit CSV, serial monitor (port auto-detect)
- Cursor editor rules under `.cursor/rules/` (contributors only)

### Post-review firmware fixes (this branch)

Boot runs virgin EEPROM init before TestMode; F1+F2 is re-checked before patch recall; boot UI settle gates all DIN and live-panel handlers. Masters: `0xFF` EEPROM guard on Bnd decode (blank-EEPROM unit showed 15, defaults to 2); checksum on import, capture-only commit to EEPROM, M6/port-A guards on commit/DUMP/sync, capture cancelled before FORMAT. ARP: `aChordPlay` raised 128→160 to match `ARP_MAX_NOTES=10` at max encoder settings (buffer was exactly tight at 8 notes; raising to 10 without resizing caused out-of-bounds reads); hold-key counter moved after duplicate check so re-pressing a held note no longer drifts `arpHoldKeysDownCount`. PC re-enters M6 remote edit; PATCH browse preserves row-1 temp messages; ARMED column LEDs survive refresh-only soft-panel updates.

Full manual test list: [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) (§1–§11, §15, boot §8).

---

## Commit history

Messages on this branch follow `type(scope): outcome` with `Why` / `Changes` / `Impact` bodies. Run `git log Matrix-Ctrlr-1.42..HEAD` for the full list.
