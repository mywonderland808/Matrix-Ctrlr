# Matrix-1000 masters SysEx (MST)

Reference for **M1000 master parameters** handled by `matrix_masters.ino` and CONFIGURE **MST** (not **GLB** controller globals).

## Terminology

| Term | Meaning |
|------|---------|
| **Masters (MST)** | 172-byte block in `matrixMastersRam[]`, EEPROM @500 (`EEPROM_MATRIX_MASTERS`). Vibrato, MIDI channel, pedals, group enables, etc. |
| **Globals (GLB)** | Ctrlr-only: `MIDI_CHANNEL`, zones, clock, mirrors, ADC filter — **not** the M1000 master block. |

## Wire format

| Item | Value |
|------|--------|
| Request (Ctrlr → synth on port A) | `F0 10 06 04 03 00 F7` |
| Reply (packed dump) | `F0 10 06 03 03` + nibbled data + 7-bit checksum + `F7` |
| **Stock Oberheim / factory reference** | **172** packed bytes → **351** bytes on the wire (`chaosmatrix.ino` factory capture) |
| **Tauntek 1.20 (field units)** | **174** packed bytes → **355** bytes on the wire |
| **Ctrlr OUT (SND / DMP after edit)** | Always **351** bytes (172-byte RAM image only) |

Layout (reply with leading `F0`):

```text
[F0] [10 06 03 03] [344 or 348 nibbles] [chk 7-bit] [F7]
 |      header 5       172 or 174 B         @len-2    @len-1
```

Checksum: sum of all **packed data bytes** (not the header), then `& 0x7F`, compared to the byte before `F7`.

The Oberheim manual often cites **352** bytes — that count typically **excludes `F0`** (351 + 1).

## Why 355 bytes? (351 vs 355)

The length difference is **not** random padding or a bad capture. It is exactly **two extra packed data bytes** before the checksum:

| Packed bytes | Nibbles | + header 5 + chk + F7 | Wire total |
|--------------|---------|------------------------|------------|
| 172 | 344 | 5 + 344 + 2 | **351** |
| 174 | 348 | 5 + 348 + 2 | **355** |

### Oberheim baseline (172 bytes)

- Service manual and [youngmonkey M1000 SysEx summary](http://www.youngmonkey.ca/nose/audio_tech/synth/Oberheim-Matrix1000.html): **172** global bytes, **351** on the wire.
- Factory dump in `chaosmatrix.ino` (comment hex) decodes to **351 / 172** with a valid checksum (see `tools/decode_masters_sysex.py` with no file argument).
- Official map ends at byte **171** (memory protect). Bytes **162–163** are unused; **164–171** are bend, bank lock, group, unison, volume invert, memory protect. **Bend** (byte **164**): **1–24** semitones; ROM default **2**. Plain byte when **1–24**; else one nibble may be **0xF** pad (`0x2F` / `0xF2` → **2**); **`0xFF`** (both nibbles `0xF`, blank EEPROM) → **2** (firmware default). **Omn / CC / PC / Uni / VIn** decode **LSB only** (`& 1`). **Group** (**166–168**): **166** = unit count (**1** = off, **2–6** = on); **167** = unit **0–15** (Ext Func 5 **G00..G15**; **0** = master); **168** = enable (**MSB** `0x80`). Active only when **166** is **2–6** and **168** MSB set; else Ctrlr forces **166=1**, **167=0**, **168=0** before SND.

### Wire bytes 172–173 (355-byte frames)

Oberheim does **not** document bytes **172–173**. On **355-byte** captures they are part of the same `03 03` frame (checksum spans all **174** packed bytes). Purpose is unknown; do not map them to CC #94 or other named parameters without evidence.

| Byte | Status | Notes |
|------|--------|--------|
| **172** | Unknown (often `0`) | Often zero on Tauntek 1.20 dumps; unchanged after **CC #94 = 127** on port A in bench tests. Detune is **runtime** CC #94 ([Gligli blog](http://gliglisynth.blogspot.com/2014/11/matrix-1000-rom-only-upgrade-v116.html)), not MST EEPROM @500. |
| **173** | Unknown (often `0`) | Not in Oberheim / Gligli / Tauntek public docs. |

Decode tool: `tools/decode_masters_sysex.py` labels these `ext_byte172_unknown` / `ext_byte173_unknown`.

**Not** the cause of 355-byte dumps:

- **Matrix-6** uses a different global map (**236** packed bytes, ~**477** wire, SysEx version **0x02** per service manual). The Ctrlr does **not** implement it — see [Matrix-6 (not supported)](#matrix-6-not-supported).
- **Gligli 1.16 ROM** (`M1000-CAT27256P-17_v116.BIN`): compared to stock **1.11**, the main masters transmit sites still use **`LDX #$00AC` (172)**—same loop count as Oberheim. Gligli’s public notes describe detune on **CC #94**, not a longer SysEx map. Expect **351-byte** dumps on 1.16 unless a different EPROM image is installed.
- **Tauntek 1.20 ROM** (`mtrx1kv120.bin`): the same **`LDX #$00AC`** sites match stock/Gligli, but the ROM is heavily rewritten elsewhere. Field units still send **355** bytes—**two trailing packed bytes** on the wire beyond Oberheim’s map; their function is **unknown** (see above).

### Ctrlr behavior

- **Import:** Accepts **351–355**. Checksum uses the full packed count on the wire (174 when length is 355).
- **RAM / EEPROM:** Only bytes **0–171** unpack into `matrixMastersRam[]` @500.
- **Outgoing SND/DMP:** Always **351** bytes (172-byte map only). Detune is **not** part of that block — re-send **CC #94** after masters dump, or use per-patch **UnisonDetune** on the Ctrlr (bankstick byte 134 / `UnisonDetune[]`), not MST EEPROM @500.

## Firmware variants

| ROM | Typical masters dump | Notes |
|-----|----------------------|--------|
| Oberheim **1.11** | **351** B | 172-byte map; ROM `LDX #172` at dump sites |
| Gligli **1.16** | **351** B (expected) | Same dump loop count as 1.11 in ROM; detune via **CC #94** |
| Tauntek **1.20** | **355** B (reported) | +2 packed bytes; **172/173** often zero (see above) |

## Hardware / routing

- **Receive** masters reply only on **Matrix port A** DIN IN (or **Core IN** for host proxy).
- **B / C / D** are TX-only on this PCB — no MST capture.
- Port A must be **M1000** in CONFIGURE **DEV** (`matrix_model_A`).

See [HARDWARE_MIDI_PORTS.md](HARDWARE_MIDI_PORTS.md).

## Matrix-6 (not supported)

**Ownership:** This file is the reference for **M1000 masters** only. Matrix-6 global SysEx is out of scope for `matrix_masters.ino` and CONFIGURE **MST**.

| Topic | Matrix-6 on the Ctrlr |
|--------|----------------------|
| **MST menu / GET / EEPROM @500** | Not available. Port A set to M6 in **DEV** → `No M1000 on port A`. |
| **Incoming M6 dump (~477 B)** | Rejected (parser accepts **351–355** B M1000 frames only). |
| **DUMP → Mst** | Skips M6 UARTs; only Matrix-1000 ports receive the 351-byte block. |
| **Patches / PC / voice SysEx** | Unchanged — use **DEV** per port and normal patch workflow. |

### Legacy firmware (~1.42 and earlier)

Before the **MST** module, `Boot()` called `SendGlobalParameters()` on **Core and every Matrix UART** (including port A). That routine:

- Read **172 bytes** from int EEPROM (`EEPROM_GLOBALPARAMETERS`), same M1000 map as today’s masters cache.
- Always transmitted **`F0 10 06 03 03`** with **351 bytes** on the wire (M1000 version **0x03**).
- Did **not** check `matrix_model` per port. Comments in source noted Matrix-6 globals (**236** bytes, version **0x02**, ~477 B wire) but **no branch** ever sent that format.

So a **Matrix-6 on port A** still received the Ctrlr’s stored **M1000-shaped** master dump at boot — not an M6 capture, and not a correct native M6 global transfer. There was no synth **GET** path for M6 masters in that firmware either.

Current firmware: **no** master SysEx at boot; capture/edit/DMP are **M1000-only** via **MST** (see §15 in [REGRESSION_CHECKLIST.md](../REGRESSION_CHECKLIST.md)).

## UI / API (short)

| Action | Behavior |
|--------|----------|
| Boot | Load EEPROM @500 → RAM; `matrixMastersValid = false`; no SysEx OUT |
| MST hub **KEY1** | Page **12**; **GET** from port A on every entry; RAM only (not EEPROM); row 1 status; 5 s timeout |
| MST exit | **Shift+PAGE** from page **12** or leave CFG: EEPROM + **SND** to port A when edited |
| **DUMP → Mst** | Valid: all M1000 UARTs; invalid: two-step template to A only |
| DAW `F0 10 06 04 03 00` on Core IN | Request on A; optional Core OUT after successful capture |

## Decode a capture (host)

From the repo root:

```bash
python3 tools/decode_masters_sysex.py capture.syx
python3 tools/decode_masters_sysex.py   # factory 351 B reference from chaosmatrix.ino
```

Paste a hex log or save the reassembled frame from a MIDI monitor. The script prints packed length, checksum, tail bytes **160–171**, and values for **172–173** on 355-byte frames (purpose unknown).

## Debug: analyze on the Mega

Enable in `Matrix_Ctrlr.ino`:

```cpp
#define DEBUG 1
#define DEBUG_master 1
#define DEBUG_router 0
#define DEBUG_CLOCK 0
```

Rebuild, flash, serial **115200**, **CFG → MST** (hub KEY1). On first entry row 1 shows **GET from port A...**; after a **355-byte** reply:

```text
MST reasm complete len=355
MST analyze reasm:complete len=355 packedB=174 hdr=OK
  chk@353 rx=55 calc=55 OK
  extra wire bytes 172..173 (Oberheim map ends at 171)
  [172] wire ext=0
  [173] wire ext=0
  [160..171] grpEnd=255 bend=12 bnkLck=0 uni=0 memProt=0
  ram[11] midiCh=… [17..20] CC=…,…,…,…
```

Checksum **MISMATCH** on some Tauntek units is expected on port A (import still OK); see Ctrlr behavior above.

## Related

- Regression: [REGRESSION_CHECKLIST.md](../REGRESSION_CHECKLIST.md) §15, §16.7  
- Oberheim map indices: `matrix_masters.h` (`MATRIX_MASTER_IDX_*`)  
- Factory 351 B reference: `chaosmatrix.ino` (comment block above `defaultMatrixMasters[]`)
