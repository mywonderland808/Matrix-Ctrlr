# Dead Code Review Report

## Scope
- Repository-wide review across `.ino`, `.h`, docs, and generated artifacts.
- Conservative policy: remove only code with strong evidence of being dead.

## Baseline and Validation Gates
- Baseline compile: `arduino-cli compile --fqbn arduino:avr:mega Matrix_Ctrlr` (pass; sketch folder must match `Matrix_Ctrlr.ino`).
- Post-cleanup compile: same command (pass).
- Manual regression gates to run on hardware after cleanup:
  - SysEx 7-byte safety and routing
  - Program Change channel boundaries
  - CC 94 unison detune behavior
  - Boot/persistence smoke and soft-key/PAGE behavior
  - Temporary LCD message lock
  - Source checklist: [REGRESSION_CHECKLIST.md](REGRESSION_CHECKLIST.md)

## Removed (low risk, verified dead)
- `device.h`
  - Removed `extern unsigned char device_seq;` (no references found).
- `Display.h`
  - Removed unused bitfields:
    - `DISPLAY_UPDATE_REQ`
    - `Display_DOUT_Req`
  - No runtime references found for either flag.
- `router.ino`
  - Removed fully commented legacy `GetBank(...)` block (no active call sites).
  - Cleaned stale comment `// can be removed` on callback disconnect line.

## Kept (still usable or uncertain runtime relevance)
- Mode/feature-gated behavior retained:
  - `FILTER_ENV_MODE_BUGGED` / `FILTER_ENV_MODE_HACKED` paths in `ui_filter.ino`, `livepanel.ino`, `ui_cfg.ino`, `router.ino`.
  - `ui_toggleSeq` plumbing across `ui_arp.ino`, `arp.ino`, `router.ino`, `ui_patch.ino`.
  - `mThru_XCc` translator routing and EEPROM persistence paths.
- Generated hex artifacts retained for now:
  - `Matrix_Ctrlr.ino.mega.hex`
  - `Matrix_Ctrlr.ino.with_bootloader.mega.hex`
  - Reason: may be intentional release artifacts; delete only if repository policy confirms source-only distribution.

## Needs Runtime Verification before removal

Open items are summarized in [TODO.md](../TODO.md) (dead code + French sweep). This section remains the audit record.

- Legacy behavior/comment hotspots:
  - `router.ino` legacy sections around MIDI routing and system config handling.
  - `ui_filter.ino` legacy filter sustain behavior toggles.
  - `livepanel.ino` behavior tied to filter mode and live parameter send paths.
- Duplicate macro ownership risk:
  - overlapping macro domains across `define.h` and `chaosmatrix.h`.
  - Keep as-is for now to avoid accidental semantic drift; consolidate only with a dedicated compatibility pass.

## Best-Practice Notes Applied
- Removed dead declarations/flags rather than leaving stale comments.
- Removed large obsolete commented implementation blocks from source.
- Used small, low-risk batch and compile gate immediately afterward.
