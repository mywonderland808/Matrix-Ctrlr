# Changelog

Firmware version: **1.5** (branch `release/1.43-mega-refactor`)  
Compared to: `Matrix-Ctrlr-1.42` (120 commits)

This release focuses on safer boot and storage, clearer CONFIGURE menus, Matrix-1000 **masters** handling, panel usability, factory test mode, and a reworked ARP/sequencer with global presets. Build targets Arduino Mega (see [docs/ARDUINO_CLI_SETUP.md](docs/ARDUINO_CLI_SETUP.md)).

---

## For users (what you will notice)

### Fixed

- **Settings less likely to be wiped on boot** — Auto factory-init of internal EEPROM runs only on clearly blank hardware, not on every partial or legacy layout.
- **Faster panel after power-on** — Live panel bar graphs and pot MIDI stay quiet for about 1.5 seconds while the rest of the UI comes up; front-panel LEDs stay off until settle completes.
- **Patch browsing** — Scrolling bank/program on the PATCH page previews names without sending MIDI to the synth until you use SND or related actions; row 0 stays correct when temporary status text is on row 1.
- **Program Change from MIDI** — Incoming program changes on each Matrix port update the correct UART and device context (including Matrix-6 vs 1000 selection).
- **Soft keys and LEDs** — Menu navigation, PAGE/SHIFT+PAGE, and “armed” column LEDs behave more consistently across EDIT, FILTER, and CONFIGURE pages.
- **ARP / sequencer** — Legato and gate timing fixes, clearer loop display, more reliable bank storage for sequence data, corrected hold-key tracking (re-pressing a held note no longer delays new-chord replacement), and the **Rand** motif now spans the full chord (its top note was previously unreachable).
- **SEQ step counter no longer glitches** — Scrubbing the play position with the encoder or `−/+` on the SEQ page (sequencer engaged but no key held) no longer runs the step readout to 255 or seemingly random values; the cursor now steps cleanly through the pattern and wraps at the loop ends. Long-standing issue, reachable via `−/+` in earlier firmware.
- **SEQ play cue survives idle panel use** — With the sequencer engaged (F2) but not key-triggered, scrubbing the play step and arming column keys no longer snaps the step readout back to 0 on the next clock tick; only a real trigger-key release (non-latched) restarts the pattern from step 1.
- **SEQ play cursor on REC off** — Leaving record mode resets the play step to **0** (play the take from the top) unless **latch** is active: then the play cursor syncs to the record cursor so a latched loop resumes from the edit position. Any idle scrubbed cue before REC is overridden on REC exit.
- **SEQ encoder works while recording** — In record mode the encoder now browses the record cursor through the existing steps (mirroring `−/+`); previously it did nothing when no column was armed.
- **SEQ non-latched legato restarts** — A new trigger key pressed before the previous one is released (legato glide) restarts the pattern from step 0; latched play still continues from the current step.
- **SEQ latch-off with key held** — Turning latch off while the trigger key is still pressed no longer sends NoteOff; playback continues until that key is released.
- **SEQ trigger release** — Releasing the sequencer trigger key (non-latched) now stops the sounding sequence note immediately on internal MIDI clock, including before the step gate ends (no stuck notes).
- **Chord memory** — Four global slots (`CHD [1][2][3][4]`); switching slots re-voices held or hold-latched trigger roots without re-pressing. With **ARP** (F1) on, chord triggers feed the arpeggiator; **F1** on/off handoffs and **F1 off with hold/latch** no longer leave stuck chord or arp notes. Chord memory and **SEQ** cannot run together. Learn finishes when you release **all** held learn notes; cancel **REC** clears an in-progress take.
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
- **Global ARP & SEQ presets (no longer per patch)** — Arpeggiator and sequencer settings are no longer stored inside each patch. They live in **16 global slots per mode** (8 factory demos + 8 user slots) in internal EEPROM, shared across all patches and ports; the last-used ARP and SEQ preset are recalled at boot. Tempo and transpose are performance-only and are **not** saved in a preset.
- **ARP preset hub + performance-first menu** — Pressing **ARP** lands on a **preset hub** (`ARP MEM SEQ MEM CHD`): **Shift+K1** / **Shift+K3** save the live ARP or SEQ state into the armed slot; **K5** jumps to chord memory. **PAGE** walks **Perform** → **SEQ** → **CHORD** → **SWG** → **Shared Setup** (terminal). **F1** / **F2** are ARP and SEQ transport. Encoder on armed hub slots auto-loads presets (16 per mode; slots 9–16 empty until saved).
- **Shared swing (SWG)** — Global shuffle on a dedicated **SWG** page (0–100%, shared by ARP and SEQ); **TrA** / **TrS** transpose moved here from Shared Setup. Replaces the old per-preset **GRV** groove control in the panel (legacy groove bytes in presets are ignored).
- **Non-destructive sequence length** — On the SEQ page, **LN** (K5; encoder or `−/+`) moves the loop boundary without erasing steps: shorten a pattern to audition a section, then re-lengthen it to get the original notes back.
- **Re-press a soft key to disarm** — Any encoder-armable column key now toggles: tap it once to arm (LED on, encoder/`+/-` edit that column), tap it again to disarm (LED off, encoder/`+/-` go idle on that page). Works across EDIT, ARP/SEQ, and CONFIGURE pages; toggle/action keys are unchanged.
- **Sequencer play direction** — On the SEQ page, **K4** now cycles the play direction when not recording: **Fwd → Rev → PnP (ping-pong) → Rnd (random)** (forward-only, wraps back to Fwd — same as the MOD split-mode key). The direction is saved **with each SEQ preset** and recalled on load/boot (existing presets stay Fwd). The K4 header live-swaps between `R/T` (while recording) and `DIR` (otherwise).

### Changed behavior

- **Cold boot patch recall** — Only the last-used Matrix port’s patch is read from bankstick immediately; other ports load when you select them (faster boot, less I2C traffic).
- **No automatic external EEPROM format on boot** — Use CONFIGURE or USB tools if banksticks need formatting.
- **Masters terminology** — “Global parameters” in old code now means **M1000 masters** (MST) vs **controller globals** (GLB); menus and docs follow that split.
- **Matrix-6 masters** — **MST** / capture / **DUMP → Mst** are **Matrix-1000 only** (port A must be 1K in **DEV**). Matrix-6 global dumps (~477 B) were never imported. Older firmware (~1.42) still called `SendGlobalParameters()` at boot on **every** Matrix port (including A): it always sent the stored **172-byte M1000** image as a **351-byte** SysEx (`03 03`), with **no** per-port model check and **no** M6-native format despite comments in source. That boot push is removed; use **MST → GET** / **DMP** on 1K units. Detail: [docs/M1000_MASTERS_SYSEX.md](docs/M1000_MASTERS_SYSEX.md#matrix-6-not-supported).
- **CONFIGURE → GLB pages reorganized** — Four pages now group by purpose: **basics** (`CH LOC CLK AdF Enc`), **mirror/routing toggles** (`XCC ECC P2D N2D`), **zone quick** (`ZOn ZId >>> LO HI` — activate/select a zone and set its split range, with `>>>` into the full editor), and the **full zone editor** (`LO HI rC tC TRN`). CLK moved onto the basics page; the former MISC page is gone.
- **Arp/seq notes-to-Core is now a global** — The old per-patch **ASd** toggle is replaced by **N2D**, a global `coreMirrorFlags` bit (`EEPROM_CORE_MIRROR`) sitting with ECC/P2D. It gates **both** ARP and SEQ output to Core OUT, survives patch/preset changes, and is included in the System-cfg SysEx dump. It is no longer stored per patch or per ARP preset. First boot after update: N2D starts **OFF** (existing stored flag byte has no bit for it).
- **GRV (groove) removed from presets** — The old per-preset groove byte is unused; swing is edited globally on the **SWG** page instead.
- **ARP DIV / SEQ SPD are musical now** — The ARP **DIV** column plays real note divisions (`trg 1/32 1/16 1/8 1/4 1/2 1/1` plus triplet/dotted steps): the engine had been using the raw index as its tick count, so quarter/half/whole arps were unreachable and half the labels were wrong. **DIV now plays the intended (slower/musical) speed**, so an existing patch may arpeggiate more slowly than before at the same setting. The SEQ **SPD** knob now **snaps** to the same musical grid instead of sweeping dozens of non-musical in-between values.
- **SEQ R/T is record-only** — Rest/Tie insertion (K4) now happens **only while recording**; outside record K4 selects the play direction (above). (The sequencer remains key-triggered: releasing/re-pressing the trigger key restarts the pattern at step 1 — **latch** it to keep it free-running.)
- **Sequencer record/play unified on F2** — The separate PLAY soft key is gone. **F2** engages the sequencer; **REC** only *suspends* playback, so leaving record resumes it. Recording is grow-only — reviewing/replacing earlier steps with `−/+` never shrinks the pattern. On REC off the play cursor resets to step 0 (audition from the top) unless latch is active, in which case it syncs to the record cursor.
- **Chord memory under ARP hold** — With **ARP hold** (Shift+F1 or sustain pedal while ACT is on), releasing a chord trigger **latches** its voicing in the arp stack (like keyboard notes). Without hold, release clears the stack. Enabling a CHD slot on a hold-latched keyboard stack re-voices at the latched root; disabling CHD under hold keeps trigger registration until hold releases.

### Upgrade / first boot notes

- After update, **check CONFIGURE → DMP** if you rely on master settings on multiple Matrix-1000s: capture or init masters on port A before a full dump.
- **Matrix-6 on port A:** **MST** is unavailable (set **DEV** or use a 1K on A for masters). Pre-MST firmware pushed a **M1000-format** global SysEx to the M6 at boot; that automatic push is gone.
- If internal EEPROM was already configured, your MIDI channel, zones, and mirrors should be preserved; truly blank boards still get a one-time global init.
- **ARP/SEQ settings are now global, not per patch:** existing patches no longer recall their own arpeggiator/sequencer settings — use the ARP preset hub to save and load them. Factory ARP/SEQ demo presets are seeded on a blank board or after EEPROM format.
- **Chord memory:** a fourth slot is available on the **CHD** page; existing slots 1–3 are kept after update (slot 4 is empty until learned).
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
| KEY2 | GLB | Chain 2 (basics) → 3 (mirror/routing) → 24 (zone quick) → 22 (zone editor) |
| KEY3 | DEV | Per-port model M1000 / M6 |
| KEY4 | DMP | Dump masters (valid → all 1K UARTs; invalid → two-tap template to A only) |
| KEY5 | SYS | Format / EEPROM operations entry |

Port **A** is the masters capture, edit, and single-port init hub (`MATRIX_DEVICE_A`).

### EEPROM / persistence

| Address / item | Purpose |
|----------------|---------|
| `EEPROM_MATRIX_MASTERS` @ 500 | 172-byte M1000 master block cache |
| `IntEepromNeedsFactoryInit()` | Boot `FORMAT_Memory(4)` only when marker/channel/tail indicate virgin or explicit legacy zero layout |
| Core mirror | `EEPROM_CORE_MIRROR` — ECC / P2D / **N2D** (arp+seq notes to Core OUT) bits, independent of `localControl` |
| Lazy patch | `EEPROM_DEVICE` slot recalled from bankstick at boot; others on `Device_Select` |
| ARP/SEQ presets @ 700+ | Global ARP/SEQ preset banks (16 slots/mode, 8 demo + 8 user) in internal EEPROM; decoupled from patches; last-used slot recalled at boot; re-seeded on `FORMAT_Memory(4)` |

### Factory test mode

- Enter: **F1 + F2** held during early boot (see `DIN_TestModeKeysHeld`, `TestMode()`).
- Banner until **KEY1**; exit/reboot **KEY2 + KEY3 + KEY4** together.
- Loads `filter_ratio` before ADC so pots respond; suppresses normal patch recall and routing while active.

### Build / tooling

- `./setup.sh --compile` — host-tool checks, Arduino cores/libs, `platform.local.txt`, optional compile
- `arduino-cli compile --fqbn arduino:avr:mega` from repo root (`Matrix_Ctrlr/`)
- Scripts under `tools/` for PatchFactory SysEx import, audit CSV, serial monitor (port auto-detect)
- Local editor config (gitignored — not in the repository)

### Testing

Full manual test list: [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) (§1–§11, §15, boot §8).

---

## Commit history

Messages on this branch follow `type(scope): outcome` with `Why` / `Changes` / `Impact` bodies. Run `git log Matrix-Ctrlr-1.42..HEAD` for the full list.
