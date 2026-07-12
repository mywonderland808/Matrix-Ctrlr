# TODO — future work

Product ideas and planned directions. Each entry is enough context to open a **Cursor plan** for implementation — not an implementation plan itself.

**Bench / release QA** lives in [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) and [docs/TEST_PLAN.md](docs/TEST_PLAN.md) only.

**Inline `TODO` / `FIXME` in source** mark line-local work; this file is for cross-cutting goals.

---

## Priorities

### 1. Menu polish (all modes)

**Idea:** Reorder and clarify CONFIGURE, PATCH, EDIT, ARP, and FILTER menus — labels, PAGE flow, soft-key semantics, and 20×2 column alignment under keys (see REGRESSION §9).

**CONFIGURE focus:** GLB four-page chain, hub wording, EEPROM ops, MST vs GLB, zone editor, PAGE LED hints.

**ARP focus:** Residual pass after hub/CHD/SWG — PAGE chain polish, headers, status text, F1/F2 transport wording.

**EDIT / PATCH / FILTER:** Same column-alignment and arm/disarm conventions as CFG (many EDIT pages predate `LCD_SOFTKEY_COL*`).

**References:** [docs/REGRESSION_CHECKLIST.md](docs/REGRESSION_CHECKLIST.md) §9; `ui_softkey_semantics.*`; `ui_cfg.h` column constants (CFG already uses them).

---

### 2. ARP pattern modulation

**Idea:** Arpeggiator motifs should reorder which chord notes play (`aChordPlay` from sorted chord), not only transpose the held chord. Engine hooks exist but behavior is not wired.

**Open:** Which motifs need custom order vs transpose-only; gate-clock path parity with internal clock.

---

### 3. SEQ shift+scrub audition

**Idea:** While browsing steps (REC cursor or idle play cue), **Shift + encoder / ±** plays a short preview of that step; plain scrub stays silent. No preview during latched or running playback.

**Open:** Preview pitch when no trigger key yet; rest/tie handling; Core OUT routing (N2D).

---

### 4. Swing — next phases

**Ideas:**

| Idea | Why |
|------|-----|
| Finer shuffle at slow ARP rates | Keep a musical 1/16 feel when step periods are longer than a 16th |
| Gentler low-end curve | Low swing values audible too late; optional perceptual mapping |
| External clock bar phase | Long DAW runs — does pair-wise shuffle stay grid-aligned? |
| Cross-clock consistency | INTCLK, Trg, and mTg should feel similar at the same swing setting |
| Humanize | Optional small random off-beat delay, separate from deterministic swing |

**Hygiene (only when editing timing/UI code):** keep ARP PAGE nav, column layout, inactive-engine gate handling, and swing phase reset consistent across pages.

---

### 5. Chord mode

**Ideas:**

- **Relative velocity voicing:** scale learned per-note velocities against a reference (e.g. lowest note) so trigger velocity sets overall level but keeps learned balance (e.g. stronger 5th). Ratio form: `played[i] = clamp(trigger × stored[i] / stored[ref])`; equal stored values → same as today. Clamp 1–127; guard zero stored velocities

---

### 6. User manual and release notes

**Idea:** End-user guide covering PATCH, EDIT, ARP/SEQ (hub, presets, CHD, SWG, REC/PLAY/latch), and CONFIGURE (GLB, MST, zones, mirrors, FORMAT). Link from [README.md](README.md).

**Idea:** Keep [CHANGELOG.md](CHANGELOG.md) and regression checklist aligned with behavior users actually see on hardware.

---

### 7. Patch morph mode

**Idea:** Use four soft keys as **patch corners** (A/B/C/D of sound, not four Matrix ports). Encoder blends between corners; LEDs show position. Large RAM and SysEx cost — design before any code.

**Open:** Which parameters morph; bankstick vs RAM for corners; live morph rate to Matrix; UI mode vs existing PATCH flow.

---

### 8. Code hygiene

**Idea:** Incremental dead-code removal per [docs/DEAD_CODE_REVIEW_REPORT.md](docs/DEAD_CODE_REVIEW_REPORT.md) (compile + regression each batch).

**Idea:** English comment sweep in older files (French section headers, legacy terms).

---

### 9. Memory and efficiency

**Idea:** If RAM/flash tighten after morph or new features — quantify `EditBuffer`, ARP/SEQ/chord state, optional soft-serial MIDI ports, PROGMEM vs RAM for tables, debug build flags.

**Trigger:** Run `arduino-cli compile` and review usage before dropping or gating features.

---

## Backlog

Smaller gaps. Hardware stress tests (e.g. bankstick GET under load) stay in REGRESSION §16 only.

| Item | Idea |
|------|------|
| **Voice group persistence** | DEV page group mode (0–5) is runtime-only; needs EEPROM slot and boot recall |
| **EDIT KEYBOARD extras** | Patch keyboard mode (P48) is on EDIT KEYBOARD; **spillover** (Matrix master param M13) has no UI yet — decide CFG MST vs EDIT coverage, avoid duplicate controls |
| **Macro consolidation** | `define.h` vs `chaosmatrix.h` — audit duplicated constants/enums in one pass |
| **Matrix send policy audit** | Centralize when soft UI may call `SendEditBuffer` / bank dumps (REGRESSION optional note: `SoftUiMatrixOutputAllowed`) |
| **Soft MIDI thru** | `softMIDITHRU` is off by default (`#customerrequest`); product decision whether to expose on CFG |
| **`LCD_Display()` stub** | Empty function in `Display.ino` — implement, wire, or delete |
