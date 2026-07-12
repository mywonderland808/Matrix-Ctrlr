# TODO — future work

**Priorities** are ordered product goals. **Backlog** collects smaller items migrated from code comments and docs.

**Release QA** stays in [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) and [docs/TEST_PLAN.md](docs/TEST_PLAN.md) — not duplicated here.

**Inline `TODO` / `FIXME` in source** mark work at a specific line (bugs, wiring). This file is for cross-cutting ideas; do not delete in-code markers unless their text was moved here.

---

## Priorities

### 1. Menu pages (reorder, structure, wording)

Reorder and restructure CONFIGURE / PATCH / EDIT / ARP / FILTER pages for clearer logic and more intuitive flow. Review labels and status text on every page.

- UI label rules: [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) §9
- Soft-key semantics: `ui_softkey_semantics.h`, `ui_softkey_semantics.ino`
- LCD/key alignment: REGRESSION §9 (`LCD_SOFTKEY_COL1..5` in `ui_cfg.h`)

### 2. ARP and SEQ

Continue clock/gate/split/preset work; see REGRESSION §13 and §16.

- **Pattern modulation:** motif-specific reordering of `aChordPlay` from `aChordSorted` is still unimplemented (`arp.ino` ~687 clock path, ~868 gate path; comment in both).
- **SEQ shift+scrub audition:** deferred; see [Backlog](#seq-shiftscrub-audition-deferred) below.

### 3. Swing / timing — next phases

**Shipped in 1.43 (regression, not TODO):** global `ui_swing` on SWG page, pair-preserving INTCLK shuffle, per-engine ARP/SEQ phase, Trg/mTg defer, gate clamp on short swung steps. See REGRESSION §13 (SWG bullet) and `swing.ino`.

**Product ideas:**

| Idea | Notes |
|------|--------|
| **Sub-step NoteOn delay (ARP)** | When `aDiv > 6`, delay NoteOn within the step so shuffle stays at true 1/16 feel at all ARP rates (not only when base period is 6 ticks) |
| **Perceptual curve** | Optional sqrt or piecewise map on `ui_swing` so low values are gentler before the Linn 50→67% range kicks in audibly |
| **MID/s24 bar sync** | Long-run DAW grid alignment on external MIDI clock — pair length is conserved per step, but bar phase vs host may still need audit |
| **Gate path QA** | `Swing_FirstNotePermille()` is shared between INTCLK and Trg/mTg defer; verify all three clock sources audibly match at 25/50/100% swing |
| **Humanize layer** | Small random micro-delay on off-beats only, separate from deterministic swing |

**Engine / UI refactors:**

| Item | Notes |
|------|--------|
| **ARP page-nav table** | Add `arp_page_next()` beside `arp_shift_prev_page()` in `softpanel.ino`; replace hand-coded `DIN_PAGE` targets in `ui_arp.ino` |
| **`LCD_SOFTKEY_COL*` on ARP pages** | SWG (TrA/TrS), hub arrows/slots, Shared Setup BPM still use magic columns; CHD row 1 uses digit offset (10/14/18) by design |
| **ARP idle fast-path** | Mirror SEQ early return in `ARP_PlayFromClockTick` when `!active_arp` (audit `lastNote` cleanup on deactivation) |
| **Gate fan-out guards** | Skip `ARP_PlayFromGateEdge` / `SEQ_PlayFromGateEdge` when that engine is inactive |
| **Hub save overlay** | Use `LCD_PrintTempRow()` instead of manual row-1 blank in `UI_Arp_HubShowSaveMessage()` |
| **Swing reset on transport / patch clock** | `Swing_ResetBeatPhase()` runs on CFG CLK change; also consider `ArpParameters_Load` when `systmClock` changes, `onClockStart()`, Trg BPM change |
| **Shared timing helpers** | Gate clamp is inline in ARP and SEQ today; optional extract: `Arp_BaseStepTicks`, `Seq_BaseStepTicks`, `Timing_GateEndTick` |

### 4. Chord mode — ideas

- Learn on lowest-note-off vs all-notes-off
- Per-interval velocity

(CHD page slot UI `[1][2][3]` with symbols under digits is done — REGRESSION §13.)

### 5. Dead code and French leftovers

Extend [docs/DEAD_CODE_REVIEW_REPORT.md](docs/DEAD_CODE_REVIEW_REPORT.md) per removal batch (compile + regression).

**French / legacy comment sweep (examples):**

- `ADC.ino`, `router.ino` — `Globales variables` → English section headers
- `seq.ino` ~482 — `liaison` → “tie”

### 6. User manual

Add `docs/USER_MANUAL.md` (or split by mode: PATCH, EDIT, ARP, CFG). Link from [README.md](README.md) when started.

### 7. Patch morph mode

**Design-first / large.** Instead of device A/B/C/D as four synths, use front-panel keys to pick four **patch corners**; encoder morphs blend A→B→C→D; LEDs show blend position.

- RAM: up to four edit buffers or bankstick slots
- Touch: `ui_patch.ino`, `device.ino`, soft-panel mode
- Open: which parameters morph, per-patch vs global mode, SysEx rate to Matrix on morph

### 8. Memory and efficiency

If RAM/flash become tight:

- `SOFTSERIAL_ENABLED` — ~1 KB for two extra MIDI ports (`Matrix_Ctrlr.ino` ~46)
- Four `EditBuffer` + ARP/SEQ/chord state — quantify before morph
- PROGMEM vs RAM for LCD / factory tables
- Debug flags; duplicate macros (`define.h` vs `chaosmatrix.h`) — see Backlog

Run `arduino-cli compile --fqbn arduino:avr:mega .` and review RAM/flash report before dropping features.

---

## Backlog

Smaller implementation gaps not covered above. Hardware QA steps stay in REGRESSION only (e.g. §16.8 bankstick stress).

| Item | Notes |
|------|--------|
| Persist voice group (`ui_groupMode` / `groupMode`, DEV CFG page, 0..5) | Runtime-only today (`group.ino`, `ui_cfg.ino`); pick EEPROM byte, load in `Boot`, save on encoder / exit CFG |
| EDIT **KEYBOARD** — possible UI additions (see list below) | Today: portamento + keyboard mode only (`ui_keyboard.ino` pages 1–2) |
| Consolidate overlapping macros `define.h` vs `chaosmatrix.h` | Dedicated pass; avoid semantic drift ([DEAD_CODE_REVIEW_REPORT.md](docs/DEAD_CODE_REVIEW_REPORT.md)) |

### EDIT KEYBOARD — possible future additions

**Already on panel:** portamento mode / rate / velocity-rate; keyboard mode (REASSIGN, ROTATE, UNISON, REAS/ROB); unison legato on/off.

**Synth parameters not in EDIT today (candidates):**

- **Spillover** (Matrix master **M13**, `spillover_enable` in packed masters ~byte 29) — documented in [docs/MATRIX6_MIDI_SYSEX.md](docs/MATRIX6_MIDI_SYSEX.md); not in `EditBuffer` or MST pages 12–17. Could live on EDIT KEYBOARD or **CFG → MST** with omni/mono.
- **MIDI mono / related globals** — overlap with **MST page 14** (`CH`, omni, CC, PC); avoid duplicating unless EDIT should mirror a subset for patch-editing context.

### SEQ shift+scrub audition (deferred)

**Goal:** Hear the step under the cursor while editing or scrubbing, without MIDI on every encoder detent. Plain scrub stays silent; **Shift + encoder** or **Shift + −/+** triggers a short preview note.

| Mode | Cursor | Shift+scrub behavior |
|------|--------|----------------------|
| REC | `seqRecStep` | Preview step at cursor (before overwrite) |
| PLAY idle (F2, not triggered) | `seqPlayStep` | Preview scrubbed cue |
| PLAY while running / latched live | — | **No audition** (would fight live output) |

**Pitch / velocity:** Match playback transposition when a trigger exists (`playSeqTrigger[0]` + `ui_TrspB`); otherwise pick a fixed preview root and document on the SEQ page. Rest → silence; tie → silence in v1.

**Implementation sketch:**

1. `SEQ_PreviewStep(stepIndex, …)` in `seq.ino` — non-blocking NoteOff (~80–120 ms via tick counter, not `delay()`).
2. Hooks in `ui_arp.ino` SOFT_PAGE2 encoder and INC/DEC when Shift held.
3. Clear preview in `SEQ_SuspendPlaybackForRecord`, `UI_Seq_StopPlayback`, REC off; call `SEQ_ReleaseSoundingNote()` before preview if playback is sounding.

**Complexity:** medium — UI gating + one preview helper + non-blocking NoteOff. No EEPROM or preset changes.

**Out of scope (later):** audition on column-key arm; preview routing via N2D; ARP-style hold preview on PATCH page.
