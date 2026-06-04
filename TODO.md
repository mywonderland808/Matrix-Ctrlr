# TODO — future work

**Priorities** are ordered product goals. **Backlog** collects smaller items migrated from code comments and docs.

**Release QA** stays in [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) — not duplicated here.

**Inline `TODO` / `FIXME` in source** mark work at a specific line (bugs, wiring). This file is for cross-cutting ideas; do not delete in-code markers unless their text was moved here.

---

## Priorities

### 1. Menu pages (reorder, structure, wording)

Reorder and restructure CONFIGURE / PATCH / EDIT / ARP / FILTER pages for clearer logic and more intuitive flow. Review labels and status text on every page.

- UI label rules: see docs/REGRESSION_CHECKLIST.md §9
- Soft-key semantics: `ui_softkey_semantics.h`, `ui_softkey_semantics.ino`
- LCD/key alignment: `docs/REGRESSION_CHECKLIST.md` §9

### Chord mode — ideas

- Learn on lowest-note-off vs all-notes-off
- Per-interval velocity
- Clearer ARP page 5 slot UI (`[1]` `[2]` `[3]`)

### 2. ARP and SEQ

Continue clock/gate/split/preset work; see `docs/REGRESSION_CHECKLIST.md` §13 and §16.

- Pattern modulation: fill `aChordPlay` from `aChordSorted` (`arp.ino` ~663, ~847).

### 3. Dead code and French leftovers

Extend [docs/DEAD_CODE_REVIEW_REPORT.md](docs/DEAD_CODE_REVIEW_REPORT.md) per removal batch (compile + regression).

**French / legacy comment sweep (examples):**

- `ADC.ino`, `router.ino` — `Globales variables` → English section headers
- `seq.ino` ~523 — `liaison` → “tie”
- `xxxdoc.ino` — large legacy doc block; archive to `docs/` or remove per repo policy

### 4. User manual

Add `docs/USER_MANUAL.md` (or split by mode: PATCH, EDIT, ARP, CFG). Link from [README.md](README.md) when started.

### 5. Patch morph mode

**Design-first / large.** Instead of device A/B/C/D as four synths, use front-panel keys to pick four **patch corners**; encoder morphs blend A→B→C→D; LEDs show blend position.

- RAM: up to four edit buffers or bankstick slots
- Touch: `ui_patch.ino`, `device.ino`, soft-panel mode
- Open: which parameters morph, per-patch vs global mode, SysEx rate to Matrix on morph

### 6. Memory and efficiency

If RAM/flash become tight:

- `SOFTSERIAL_ENABLED` — ~1 KB for two extra MIDI ports (`Matrix_Ctrlr.ino` ~46)
- Four `EditBuffer` + ARP/SEQ/chord state — quantify before morph
- PROGMEM vs RAM for LCD / factory tables
- Candidates to gate: `xxxdoc.ino`, debug flags, duplicate macros (`define.h` vs `chaosmatrix.h`)

Run `arduino-cli compile --fqbn arduino:avr:mega .` and review RAM/flash report before dropping features.

---

## Backlog

Smaller implementation gaps not covered above. Hardware QA steps stay in [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) only (e.g. §16.8 bankstick stress).

| Item | Notes |
|------|--------|
| Persist voice group (`ui_groupMode` / `groupMode`, DEV CFG page, 0..5) | Runtime-only today (`ui_cfg.ino`); pick EEPROM byte, load in `Boot`, save on encoder / exit CFG (`define.h`) |
| EDIT **KEYBOARD** — possible UI additions (see list below) | Today: portamento + keyboard mode only (`ui_keyboard.ino` pages 1–2); all `EB_*` voice fields for this group are already exposed |
| Consolidate overlapping macros `define.h` vs `chaosmatrix.h` | Dedicated pass; avoid semantic drift ([docs/DEAD_CODE_REVIEW_REPORT.md](docs/DEAD_CODE_REVIEW_REPORT.md)) |
| Drop committed `Matrix_Ctrlr.ino.*.hex` if repo is source-only | Artifacts present at repo root |
| `xxxdoc.ino`: move spec to `docs/` or exclude from sketch | Not referenced by build logic; still compiled with sketch |

### EDIT KEYBOARD — possible future additions

**Already on panel:** portamento mode / rate / velocity-rate; keyboard mode (REASSIGN, ROTATE, UNISON, REAS/ROB); unison legato on/off.

**Synth parameters not in EDIT today (candidates):**

- **Spillover** (Matrix master **M13**, `spillover_enable` in packed masters ~byte 29) — voice-stealing when poly is full; documented in `xxxdoc.ino`; not in `EditBuffer` or current MST pages 12–17. Could live here for user workflow, or on **CFG → MST** with omni/mono.
- **MIDI mono / related globals** — overlap with **MST page 14** (`CH`, omni, CC, PC); avoid duplicating unless EDIT should mirror a subset for patch-editing context.
