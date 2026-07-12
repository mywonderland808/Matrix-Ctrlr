# Matrix-Ctrlr — Pre-merge Test Plan (tester manual)

Use this checklist **before merging a release branch into `master`**. It is the step-by-step manual for field testers; detailed rationale and edge cases live in [REGRESSION_CHECKLIST.md](REGRESSION_CHECKLIST.md).

**Typical use:** finish development on a release branch (e.g. `release/1.43-mega-refactor`), flash the candidate build, run this plan, sign off at the bottom, then merge.

---

## Session record

| Field | Value |
|-------|-------|
| Date | |
| Tester | |
| Board / unit ID | |
| Branch under test | |
| Firmware build / git ref | |
| Matrix devices connected (A/B/C/D) | |
| Port A model (M1000 / M6) | |
| Base MIDI channel (`MIDI_CHANNEL`) | |
| Notes | |

---

## Before you start

- [ ] Hardware connected for every Matrix port you will exercise (A/B/C/D as used).
- [ ] **MIDI wiring:** Only **Core** and **Matrix A** have DIN **RX** on the PCB; **B/C/D are TX-only** ([HARDWARE_MIDI_PORTS.md](HARDWARE_MIDI_PORTS.md)). PATCH **GET** and **MST GET** need **port A** (or Core IN for host dumps).
- [ ] MIDI source available (keyboard, DAW, or controller).
- [ ] Unit booted normally with a known bank/patch state (or note virgin-board exceptions below).
- [ ] MIDI monitor available on Core IN and on the Matrix port under test (recommended for §13–§16).

---

## A. Build and boot smoke

- [ ] `arduino-cli compile --fqbn arduino:avr:mega .` from repo root exits **0**.
- [ ] Flash firmware; serial boot log shows **`End of Boot.`**
- [ ] After power-on, wait **≥ 1.5 s** before pot/button MIDI tests (boot UI settle).

---

## B. Factory test mode (F1 + F2)

- [ ] Hold **F1 + F2** during early boot → enters test mode (skips normal patch recall).
- [ ] Serial prints **`TestMode()`**; banner on LCD until **KEY1**.
- [ ] After **KEY1**, row 0 shows **`--- TEST MODE ---`**.
- [ ] Press front-panel keys → row 1 shows DIN name + On/Off; matching LEDs respond.
- [ ] Turn pots → row 1 shows pot name + value (0–127); pots are responsive (filter ratio loaded before ADC).
- [ ] **INC** lights MIDI **IN** activity LED; **DEC** lights MIDI **OUT** activity LED.
- [ ] Turn encoder → clockwise/counter-clockwise indicated on LCD.
- [ ] Hold **KEY2 + KEY3 + KEY4** together → reboot to normal operation.

---

## C. Boot, persistence, and lazy patch load

### Cold boot behavior

- [ ] LED chase at boot ends with **all LEDs off**.
- [ ] During first **~1.5 s**, row 1 stays PATCH soft keys (no live-panel bar graph).
- [ ] During settle, pot moves and live-panel buttons do **not** paint bars or send live MIDI.
- [ ] Front-panel LEDs stay **off** during settle; first LED commit after settle shows patch/mode LEDs.
- [ ] Matrix sound does **not** auto-receive a full **SendEditBuffer** from recalled library slot; Ctrlr **RAM + LCD** reflect last bankstick slot. Sync hardware with **SND** or DAW if needed.

### Settings restored after power cycle

- [ ] Last used device, bank, and patch restored.
- [ ] Ctrlr globals restored: zones, clock source, mirror flags, base MIDI channel, local control.
- [ ] M1000 masters cache loaded from int EEPROM @500 into RAM (**no** master SysEx sent at boot).
- [ ] Last-used **ARP and SEQ preset slots** restored; hub row 1 slot numbers **match** loaded live state (REGRESSION §13 boot preset sync).

### Lazy patch load (faster boot)

- [ ] Cold boot recalls bank/patch numbers for A–D from int EEPROM but reads bankstick **only** for last-used device.
- [ ] Other ports load patch from bankstick when you **Device_Select** (MATRIX A–D keys).
- [ ] Switching A→B clears encoder browse preview (no stale temporary row).

### EEPROM safety

- [ ] **No** automatic external bankstick FORMAT on boot (use CFG **Shift+Bnk** or USB hostlink if needed).
- [ ] Int EEPROM auto-init runs **only** on clearly blank hardware (`IntEepromNeedsFactoryInit`), not on normal configured units.
- [ ] Repeated edit/save cycles cause no unintended EEPROM side effects.

### Port model (CFG → DEV)

- [ ] Each port can be set **M1000** or **M6**; setting persists across reboot.
- [ ] Erased **0xFF** model bytes read as M1000.

---

## D. SysEx and MIDI routing (§1)

### Masters request (port A = M1000)

- [ ] Send `F0 10 06 04 03 00 F7` on **Core IN** → controller requests masters on **port A**.
- [ ] After **351-** or **355-byte** reply, Core OUT receives RAM snapshot.
- [ ] **Port A = M6:** no request, no Core OUT for masters.
- [ ] Cold boot: **no** proactive master OUT until this request or CFG **DMP → Mst**.

### Edit buffer and parameters

- [ ] Send `F0 10 06 04 04 00 F7` → current edit buffer returned on Core OUT.
- [ ] Send parameter `F0 10 06 06 <param> <value> F7` → **only** the selected device updates.
- [ ] Send malformed/short SysEx (< 4 bytes payload) → no crash, reset, or unexpected patch change.

### Voice dump checksum (§16.1)

- [ ] Valid single-patch or edit-buffer dump (`0x01` / `0x0d`) → normal RAM/LCD update.
- [ ] Same dump with checksum byte (index `length - 2`) altered by +1 → message **ignored** (no EditBuffer merge).
- [ ] **PATCH → GET** (KEY1) with Matrix **A** selected + valid dump on A IN → `EditBuffer received` or `Patch received OK`.
- [ ] Select **B/C/D**, press **GET** → `GET needs Matrix A IN`; no SysEx request to synth.
- [ ] Corrupt checksum on Core IN only; valid dump on **A IN** still merges.

---

## E. Program Change (§2)

- [ ] PC on channel `MIDI_CHANNEL` → device **A** only.
- [ ] PC on `MIDI_CHANNEL + 1` → device **B** only.
- [ ] PC on `MIDI_CHANNEL + 2` → device **C** only.
- [ ] PC on `MIDI_CHANNEL + 3` → device **D** only.
- [ ] PC on `MIDI_CHANNEL + 4` → ignored safely (no wrong device, no corruption).
- [ ] Display shows expected selected device and patch.
- [ ] On **Patch page 1**, incoming PC clears encoder browse preview; row 0 shows new program.
- [ ] Incoming PC applies correct port context (`device`, UART, matrix model) before bankstick load.
- [ ] **Matrix-6:** After PC on M6 port, remote-edit mode active if live panel or M6 SysEx is used.
- [ ] PC / device switch does **not** reload ARP/SEQ musical settings (global presets decoupled from patches).

---

## F. CC 94 Unison Detune (§3)

- [ ] CC 94 on each device channel (`MIDI_CHANNEL` … `+3`) → detune applied to **matching device only**.
- [ ] Fast repeated CC 94 → no cross-device contamination or instability.
- [ ] CC 94 on out-of-range channels → safely ignored.

---

## G. Patch name edit (§4)

- [ ] Edit page 2: cursor left from position 0 wraps cleanly to position 7.
- [ ] Cursor right from position 7 wraps to position 0.
- [ ] INC/DEC at each cursor position changes **only** the active character.
- [ ] No garbage characters, lockups, or cursor jumps.

---

## H. Bank request freshness (§5)

- [ ] Request bank N, then bank M immediately → request payload changes each time.
- [ ] Returned bank content matches requested bank.

---

## I. CONFIGURE encoder and navigation (§6, §16.7)

### CFG hub and PAGE behavior

- [ ] **CFG** hub: plain **PAGE** alone → **stays** on hub (does not jump to SYS).
- [ ] **CFG → SYS (KEY5)** → row 0 `EEPROM OPERATIONS`; row 1 `Ext Int Bnk Fac Glob`.
- [ ] Unshifted format keys → brief `Shift+KEYn=format` message.
- [ ] **Shift+PAGE** from SYS → returns to CFG hub.

### MST chain (port A = M1000)

- [ ] **CFG → MST (KEY1)** → GET from port A on entry (`GET from port A...` / `Masters GET OK`).
- [ ] Row 0 shows **`M1K Globals (MST)`** on page 11.
- [ ] PAGE through MST pages 11→…→17 → **stays** on terminal page; **Shift+PAGE** steps back.
- [ ] On MST pages 11–17, encoder edits **RAM only** (no immediate EEPROM/SysEx per parameter).
- [ ] **Shift+PAGE** on page 11 (or leaving CFG from MST) when dirty → **SND** to port A + EEPROM (`Masters -> port A`).
- [ ] Short temp messages (GET, SND) → **no** wave-name garbage on row 1.

### MST — port A = M6

- [ ] **CFG → MST** → `No M1000 on port A`; remain on hub.

### MST — capture and DUMP

- [ ] **MST GET** timeout → `GET timeout port A` or `No Masters received`.
- [ ] Re-enter **MST** with valid capture → no redundant capture prompt.
- [ ] **CFG → DMP → Mst (KEY4)** when **valid** → masters sent to **all M1000 UARTs**.
- [ ] **DMP → Mst** when **invalid** → first KEY4: `Masters not captured` / `KEY4 -> Init MST @A`; second KEY4 sends factory template to **port A only** (never Core).
- [ ] Blank EEPROM unit: CFG **MST** shows **Bnd = 2** (not 15).

### GLB chain

- [ ] **CFG → GLB**: PAGE chain **2 → 24 (CLK/ZOn/ZId) → 22 (zones) → 3 (AdF/Enc)** → hub.
- [ ] **Shift+PAGE** steps back through chain.
- [ ] **KEY1** on GLB page 1 arms base **MIDI channel**; EEPROM updates on PAGE to CLK/split, CFG hub, or leaving CFG.
- [ ] **KEY2–KEY5** (LOC, XCC, ECC, P2D) → EEPROM updates **immediately**.
- [ ] **GLB mirror page:** **N2D** (K4) toggles ARP+SEQ notes to Core OUT; persists in EEPROM; survives reboot (REGRESSION §13 N2D).

### DEV

- [ ] Per-port M1000/M6 setting persists; switching port A to M6 invalidates masters valid flag.

### CFG MST pages — encoder

- [ ] On MST pages 11–14 (and 15–17), press each edit button and turn encoder → only selected parameter updates; display always refreshes.

### CLK change and swing phase

- [ ] On GLB page 24, step **CLK** (INT → Mid → Trg → …); with swing > 0, confirm no stuck notes or runaway defer after source change.

---

## J. Signed encoder edge cases (§7)

- [ ] Exercise values around **0**, **63**, **65**, **127** with INC and DEC.
- [ ] Wrap/step behavior consistent; no unintended jumps.

---

## K. Soft keys, PAGE LED, INC/DEC (§9)

- [ ] Hub screens (Cfg root, Edit group picker, **ARP preset hub**): five soft-key LEDs off where applicable; LCD labels aligned under keys.
- [ ] Terminal page: plain PAGE does nothing; PAGE LED **off**.
- [ ] Hold **SHIFT**: PAGE LED on where **Shift+PAGE** is available; release SHIFT → LED matches plain PAGE again.
- [ ] **INC/DEC** on Patch page 1 and Edit 2/3 → one encoder step (same as knob).
- [ ] **INC/DEC** on Filter/Osc/Env/Kbd/Matrix edit pages → nudge **armed** column.
- [ ] ARP **SEQ** page (page 2): **+/-** dedicated to record/play step (not encoder mirror when LN armed — see §P).
- [ ] Cfg **GLB → CLK/ZOn/ZId** (page 24): arm **CLK** or **ZId**; +/- and encoder step the armed field only.
- [ ] Cfg **GLB zone** page (22): +/- inert; zone id on page 24 **ZId**.
- [ ] No crash or spurious mode change on pages where +/- is inert.
- [ ] **ARMED KEY LED** stays lit after arming until mode/page changes, another KEY replaces focus, or external patch load clears overlays.
- [ ] No-op PAGE on last page does **not** clear arm LED.
- [ ] After full EditBuffer replace (patch receive, bank slot, SysEx GET, `Read_Patch_From_BS`), KEY arm overlays clear.
- [ ] On pages where a KEY has no action, its LED does **not** flash on press.
- [ ] **Shift+PAGE** outside Cfg moves back one soft page; in Cfg MISC/DUMP reaches hidden FORMAT when applicable.
- [ ] **ARP menu Shift+PAGE:** backward chain **Setup → SWG → CHD → SEQ → Perform** (stops at Perform); forward **Perform → SEQ → CHD → SWG → Setup** (Setup terminal).

---

## L. Local control and Core mirror (§10)

### Three separate policies (verify independently)

- [ ] **`localControl` (GLB → LOC):** Gates menu/Patch soft-UI pushes to Matrix DIN (SND, SBUF, RST, INC/DEC bank+program); does **not** gate Core OUT mirroring.
- [ ] **`ECC` mirror (GLB → KEY4 on mirror page):** Inbound CC on device channels echoed to Core OUT when not handled by CC→SysEx path.
- [ ] **`P2D` mirror (GLB → KEY5 on mirror page):** Patch navigation (INC/DEC/encoder on Patch page) sends bank+program on Core OUT when enabled.

### Incoming Program Change

- [ ] **`localControl` ON:** BS load + SendEditBuffer to Matrix port; bank follows per-channel Bank Select (CC0/CC32) into `uBank[device]`.
- [ ] **`localControl` OFF:** Matrix receives Bank + PC on UART, then GET edit buffer SysEx; RAM/name update when dump returns (brief LCD mismatch acceptable until SysEx completes).

### Bank Select on Core IN

- [ ] CC0/CC32 on each device channel updates **`uBank` for that device**, not only the UI-selected Matrix.

### DAW feedback loop (optional)

- [ ] If Core OUT wired back to Core IN, note mirrored traffic can loop; host filtering may be required.

---

## M. MIDI zones (§16.2)

- [ ] **CFG → GLB → PAGE** to **CLK/ZOn/ZId** page (24); arm **ZId**, step zone **A–D**; **PAGE** to zone map (**Lo Hi rC tC Tr**).
- [ ] Factory-style layout: zones A–D often **rCH 1–4**, each **Lo 0 / Hi 127** (no overlap) — note baseline.
- [ ] Zone **A**: **rCH = 1**, **Lo = 0**, **Hi = 80** — saves in RAM.
- [ ] Zone **B**: **rCH = 1**, **Lo = 40**, **Hi = 127** (overlaps A) → encoder shows **`Overlap! same rCH`**; value **unchanged**.
- [ ] Fix B: **Lo = 81**, **Hi = 127** (adjacent, no overlap) → edit accepted.
- [ ] **PAGE** away from zone page → **ZONE_SaveIfValid** writes EEPROM (power-cycle optional confirm).
- [ ] Overlap in RAM only + **PAGE** to leave → **stays** on zone page with overlap message.
- [ ] **CLK/ZOn/ZId** page: **ZOn** (KEY3) try **On** while overlap present → **stays Off** with overlap message.
- [ ] Resolve overlap; enable **ZOn**; play notes in each zone range → each routes once to its **tC**.
- [ ] Deliberate overlap in RAM: col 18 row 1 on zone page (22) shows **`!`**; col 15 row 1 on page 24 shows **`!`** next to zone letter.
- [ ] (Optional) Corrupt overlapping zone bytes in EEPROM, reboot → zones reset to defaults, **ZOn off**, EEPROM repaired.
- [ ] **ZOn** on, valid zones: one note matching **one** zone → **one** NoteOn on that zone’s **tC**.

---

## N. External EEPROM format and patch SysEx (§11)

Reach **CFG → SYS (KEY5) → EEPROM OPERATIONS**. Every destructive action requires **Shift** held.

- [ ] Unshifted format key → row 1 shows `Shift+KEYn=format`.
- [ ] **Shift+KEY1 (Ext):** Erases all four banksticks; progress on LCD; reboot after ~1.8 s. *(Several minutes; main loop blocked — clock ticks missed; LCD shows page progress.)*
- [ ] **Shift+KEY2 (Int):** Erases internal EEPROM; reboot.
- [ ] **Shift+KEY3 (Bnk):** Inits tones on mem_0/mem_2 + **BNKx:yz** metadata banks 0–9; no reboot; ends `Tone + metadata OK`.
- [ ] **Shift+KEY4 (Fac):** Factory ROM names on banks **2–9** only; tones unchanged.
- [ ] **Shift+KEY5 (Glob):** Sys config + master params @500 + tail clear; reboot; next boot reloads masters into RAM.
- [ ] From DAW: **CC0 + PC** on MIDI4/MIDI5 (devices C/D) → correct bank/program on channels `+2` / `+3`.
- [ ] Single patch SysEx (store-to-slot) vs edit buffer (transient RAM) → bankstick updated **only** when UX implies save.

---

## O. Temporary LCD messages (§12)

- [ ] SAV / store confirmations remain visible for full hold interval (~1.8 s).
- [ ] While temp message active, DIN/ENC redraw does **not** immediately overwrite row 1.
- [ ] While temp message active, menu keys (**PATCH**, **EDIT**, **ARP**, **CFG**) still switch mode immediately.
- [ ] After hold expires, UI returns to correct softpanel; LEDs consistent.
- [ ] Hub **Shift+save** messages (`ARP slot NN saved` / `SEQ slot NN saved`) display cleanly on row 1.

---

## P. ARP and sequencer (§13, §16.3, §16.7)

*This section covers the performance-first ARP menu, global presets, swing, and SEQ editor — the main focus of the current release branch.*

### P.1 ARP button lands on preset hub (page 6)

- [ ] Press **ARP** → hub page (`ARP MEM SEQ MEM CHD`), **not** Perform.
- [ ] Row 1: **K1/K3/K5** down arrows jump to Perform / SEQ / CHD; **K2/K4** show ARP/SEQ slot numbers.
- [ ] **K2/K4** arm slot browse (encoder auto-loads filled slots; empty user slot `*` = no-op on load).
- [ ] **Shift+K1** saves live ARP → selected slot; **Shift+K3** saves SEQ → brief confirmation on row 1.
- [ ] **16 slots** per side (1–8 factory demos on virgin EEPROM; 9–16 user, `*` when empty).
- [ ] Power-cycle: hub slot numbers match last-used presets loaded at boot.

### P.2 ARP menu navigation

- [ ] **PAGE** forward from hub → Perform (1) → SEQ (2) → CHD (5) → SWG (4) → Shared Setup (3); **Setup terminal** (PAGE no-op).
- [ ] **Shift+PAGE** backward: Setup → SWG → CHD → SEQ → Perform (stops at Perform).
- [ ] **ARP button** from any ARP-menu page → returns to hub.

### P.3 Perform page (page 1 — `TYP DIV MLTP GAT OCT`)

- [ ] All five columns encoder-armed; DIV labels span full musical grid (`trg` … `1/1.`).
- [ ] DIV change with chord held → audible rate matches label (timing uses `arp_div[]` ticks).
- [ ] Gate **0** → legato through full subdivision; release at boundary only.
- [ ] Motif **0..9** (`Ordr` … `Divg`) — no stuck/silent steps with ≥3 notes / ≥2 octaves.

### P.4 Shared Setup (page 3 — `MOD SPL BPM`)

- [ ] **K1 MOD** cycles **AxS → A/S → S/A** (toggle, not encoder-armed).
- [ ] **K2 SPL** / **K3 BPM** encoder-armed; SPL learn-by-note works when armed in split modes.
- [ ] **TrA / TrS not on this page** (moved to SWG).
- [ ] Loading an **ARP preset** does **not** change split MODE/NOTE (shared per-patch only).

### P.5 SWG page (page 4 — `SWG TrA TrS`)

- [ ] **K1 SWG** 0–100%; **0** = straight; **≥25%** audible shuffle on INTCLK; **100%** ≈ triplet (8+4 @ 1/16).
- [ ] **K4 TrA**, **K5 TrS** — performance transpose; **not** stored in ARP/SEQ presets.
- [ ] Swing with ARP gate **0** still adjusts freely (does not rewrite gate).
- [ ] **SEQ armed but not playing:** ARP swing on INTCLK stays stable (idle SEQ must not corrupt phase).
- [ ] **Trg / mTg** (CFG CLK): second edge of each pair defers when swing > 0; no stuck notes after clock-source change.

### P.6 CHD page (page 5)

- [ ] Row 0: `CHD [1][2][3][4]`; row 1: **K1 REC** (fixed `REC ` label).
- [ ] Slot symbols **`*` / `.` / `o`** sit under digits **1 / 2 / 3 / 4** (cols 6/10/14/18).
- [ ] **K2–K5** toggle slots 1–4; tap active slot again → disables chord memory (no separate master-off key).
- [ ] Learn ≥2 notes; release **all** held notes → learn completes (not on first note-off). Cancel REC → slot cleared.
- [ ] **ARP ACT + Shift+F1 hold:** trigger chord root, release → voicing stays in arp stack and keeps arping; **hold off → arp stops** (no lingering chord voicing).
- [ ] **ARP hold + slot change while trigger held:** re-voices in stack; release after switch latches the **new** slot voicing.
- [ ] **ARP hold + slot change after trigger released (latched):** stack re-voices to new slot without re-pressing roots.
- [ ] **CHD trigger held, then F1 (ACT):** no stuck direct notes; voicing moves into arp stack.
- [ ] **CHD trigger held (no ARP hold), then F1 off:** direct voicing restored; no stuck arp notes.
- [ ] **CHD + ARP hold/latch, then F1 off:** all notes stop; no stuck direct or arp voicing.
- [ ] **Shift+F1** with CHD root held (ARP was off): hold key count stays one-per-trigger, not per interval.
- [ ] **Hold-latched arp stack, then enable CHD slot:** stack re-voices to slot intervals at latched trigger root (lowest pitch when no playArpTrigger).
- [ ] **Multiple CHD triggers latched → F1 off → F1 on:** all triggers restore into arp stack.
- [ ] **Disable CHD (tap active slot) under ARP hold, then re-enable slot:** triggers still registered; no re-press required.
- [ ] **CC64-only hold** with CHD latch: pedal up stops arp (CHD flush before latch release).

### P.7 WYSIWYG activation (F1 / F2)

- [ ] **F1** (ARP ACT) / **F2** (SEQ play) load the **hub-selected slot** for that side.
- [ ] Empty hub slot + activation → no-op (live edits preserved).
- [ ] **AxS:** F1 while SEQ on → SEQ off **and** ARP on (regression).
- [ ] **F2 during REC** → commit length, exit to PLAY (does not toggle engaged SEQ off).
- [ ] **F1** = ACT steady; **Shift+F1** = hold blink; **F2** = PLAY steady; **Shift+F2** = latch blink (Patch page too).
- [ ] CC64: ACT → hold; SEQ play → latch; does not change F1/F2 blink flags.

### P.8 Note stack, split, and routing

- [ ] **ARP ACT** on; routing on; clock running.
- [ ] Hold **10** distinct notes → all arpeggiate; **no** duplicate raw NoteOn per key (MIDI monitor).
- [ ] Add **11th** note → **oldest** dropped; **no** new raw NoteOn for that key.
- [ ] **A/S** or **S/A** split: ARP-side keys → **single** NoteOn per key (no arp + direct double trigger).
- [ ] **N2D** on → ARP and SEQ engine notes appear on Core OUT when enabled.

### P.9 SEQ editor (page 2 — `SPD REC NOTE R/T LN`)

- [ ] Headers: **K3 NOTE** readout only (no PLAY key — F2 is play).
- [ ] **K4** header swaps **R/T** (REC) ↔ **DIR** (not REC); R/T insert only while recording.
- [ ] **REC:** plain K2 overdub from step 0; **Shift+K2** fresh pattern; grow-only length; cursor **−/+** does not change LN.
- [ ] **DIR** (not REC): Fwd / Rev / PnP / Rnd cycles on K4; stored per SEQ preset (byte 66); survives SAVE and reboot.
- [ ] **LN (K5):** resize 1..32 idle or playing (non-destructive); not during REC.
- [ ] **PLAY + LN not armed:** encoder/± nudge play step (not length).
- [ ] **SPD** snaps musical grid; **+/-** steps grid when K1 armed.
- [ ] Rest / Tie in recorded pattern → correct playback (tie holds, rest silent).
- [ ] SEQ engaged through REC: latch keeps running across record pass; plain trigger cleared on REC enter.

### P.10 Presets and patch decoupling

- [ ] Patch load / device switch / PC → **does not** change ARP/SEQ musical settings (only transport clears).
- [ ] SAVE hub slot → reload / reboot → settings return; **swing / transpose not in preset**.
- [ ] `Write_Bank_To_BS` persists ARP/SEQ bytes with patch; patch recall still ignores them for live performance state.
- [ ] Legacy bankstick without marker **0x2E** @ byte 126 remaps once; **0x2F** @ byte 127 for MOD.

### P.11 Multi-device

- [ ] Matrix **B** (or C/D) selected: SEQ latch + chord memory → notes on **that** port.
- [ ] Edit ARP/SEQ globally; device switch does not per-device store musical state.

### P.12 Patch browse and names (Patch page 1)

- [ ] Encoder scroll updates row 0 only; EditBuffer/arp/seq unchanged; ~5 s idle revert.
- [ ] **ENC click** commits browse; **INC/DEC** load immediately.
- [ ] Banks **0–1**: **BNKx: yz** when metadata blank; banks **2–9**: bankstick name; **ALT** = factory catalog.
- [ ] Full 100-patch bank SysEx → each slot **8-byte name** preserved on bankstick.

### P.13 SEQ regression (field test)

- [ ] **SEQ play (no latch):** release trigger key before step gate ends → sequence note stops (no stuck note on INTCLK).
- [ ] **SEQ play:** F2 off while running → all sequence notes stop.
- [ ] SEQ play + clock; hold **two** keys in SEQ zone (split) → **no** stuck notes on retrigger/overlap.
- [ ] High swing + short SEQ steps → no stuck notes (gate clamp on swung off-beats).

---

## Q. Chord memory (§16.4)

- [ ] Select **Matrix B** (or C/D); confirm MIDI to that port (**SND** test).
- [ ] **CHD page:** learn slot (≥2 notes, release) → learn completes; symbol **`o`** while learning.
- [ ] Play root → chord on **selected** port (not A).
- [ ] Power-cycle → chord slot still plays from int EEPROM (@44+).
- [ ] Toggle slot off by re-tapping active slot.

---

## R. Deferred bankstick + chord EEPROM (§16.8)

- [ ] PATCH receive with STORE mode from Core IN → patch on bankstick; MIDI not stalled during I2C.
- [ ] **100-patch bank GET** on port A → F1 LED progress; all 100 slots on bankstick; no misalignment.
- [ ] Learn chord slots 1–4; power-cycle → recall still works.

---

## S. M1000 masters — DAW and terminology (§15)

- [ ] Boot: EEPROM @500 → RAM; **valid = false**; **no** master SysEx OUT.
- [ ] DAW Core IN `F0 10 06 04 03 00 F7` → capture on port A; Core OUT after 351/355 capture when proxy pending.
- [ ] DAW request **blocked** if port A = M6.
- [ ] **Shift+Glob** → default masters to @500; valid cleared; no auto-send.
- [ ] **Shift+Int** → FORMAT_Memory(2); masters invalidated.
- [ ] Terminology: **MST** = Matrix-1000 masters; **GLB** = controller globals (not the same block).

---

## T. USB factory import — hostlink (§14)

*Bench / factory use; optional for field units.*

- [ ] Preconditions: firmware with hostlink; USB @ 115200; serial monitor **closed**; wait for `End of Boot.`
- [ ] Run `python3 tools/import_patchfactory_serial.py` (or `--port …`).
- [ ] LCD: `USB factory import` / `Waiting for host`.
- [ ] Full run: 800 patches ACK; progress bar on row 1; serial ends with **`OK`** then temp message `Factory import done`.
- [ ] **Cancel** (Ctrl+C): `Import cancelled`; resume with `--start-bank` / `--start-patch`.
- [ ] Packet to bank **1** during import → `ERR bank`, no bankstick change.
- [ ] **`--tone-only`:** mem_0/2 only; names/metadata unchanged.
- [ ] After **END:** hostlink passive; playing/MIDI unaffected.

---

## U. Final sign-off

### Section complete

- [ ] A — Build and boot smoke  
- [ ] B — Factory test mode  
- [ ] C — Boot and persistence  
- [ ] D — SysEx and MIDI routing  
- [ ] E — Program Change  
- [ ] F — CC 94 Unison Detune  
- [ ] G — Patch name edit  
- [ ] H — Bank request freshness  
- [ ] I — CONFIGURE menus  
- [ ] J — Signed encoder  
- [ ] K — Soft keys and PAGE LED  
- [ ] L — Local control and mirrors  
- [ ] M — MIDI zones  
- [ ] N — EEPROM format  
- [ ] O — Temporary LCD messages  
- [ ] P — ARP and sequencer *(hub, SWG, CHD, presets — branch focus)*  
- [ ] Q — Chord memory  
- [ ] R — Bankstick GET + chord EEPROM  
- [ ] S — M1000 masters / DAW  
- [ ] T — USB factory import *(if applicable)*  

### Pre-merge critical path (minimum before merge to master)

- [ ] Compile + boot smoke (§A)  
- [ ] Voice SysEx checksum reject (§D)  
- [ ] Zone overlap blocked + valid split saved (§M)  
- [ ] ARP hub: boot slot sync + WYSIWYG F1/F2 activation (§P.1, §P.7)  
- [ ] ARP menu PAGE / Shift+PAGE chain (§P.2, §K)  
- [ ] SWG swing: straight / ~50% / 100% on INTCLK; idle SEQ does not break ARP swing (§P.5)  
- [ ] CHD slot UI + ARP hold handoff (§P.6, §Q)  
- [ ] ARP 10 notes / 11th steal / no split double NoteOn (§P.8)  
- [ ] AxS F1↔F2 mutual activation (§P.7)  
- [ ] SEQ REC/PLAY/latch + DIR preset recall; trigger release / F2 off leave no stuck notes (§P.13)  
- [ ] Chord on selected port + power-cycle recall (§Q)  
- [ ] CFG PAGE / MST GET / LCD temp text clean (§I)  

### Merge approval

| | |
|--|--|
| **Result** | ☐ Pass &nbsp;&nbsp; ☐ Pass with notes &nbsp;&nbsp; ☐ Fail |
| **Blocking issues** | |
| **Tester signature** | |
| **Date** | |
| **Approved for merge to `master`** | ☐ Yes &nbsp;&nbsp; ☐ No |

---

*Detailed notes: [REGRESSION_CHECKLIST.md](REGRESSION_CHECKLIST.md). Wire formats: [M1000_MASTERS_SYSEX.md](M1000_MASTERS_SYSEX.md). Release history: [CHANGELOG.md](../CHANGELOG.md).*
