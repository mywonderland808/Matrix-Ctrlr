/*
   arpseq_presets.ino
   Global ARP/SEQ performance presets in internal EEPROM, decoupled from patches.

   Layout (see define.h):
     magic @ EEPROM_ARPSEQ_PRESET_MAGIC, last-used ARP/SEQ slot bytes,
     ARP bank: ARP_PRESET_COUNT x ARP_PRESET_BYTES from EEPROM_ARP_PRESET_BASE,
     SEQ bank: SEQ_PRESET_COUNT x SEQ_PRESET_BYTES from EEPROM_SEQ_PRESET_BASE.

   Slots per mode: ARP_PRESET_COUNT / SEQ_PRESET_COUNT = 16.
     0..7  = factory demos (filled, overwritable)
     8..15 = user slots (empty at init; a '*' marker shows on the ARP preset page)

   ARP preset bytes:  0 motif, 1 div, 2 mltp, 3 gate, 4 octave,
                      5 reserved (was transposeA; transpose is performance-only, not stored),
                      6 reserved (legacy groove; swing is global ui_swing), 7 send-notes,
                      8 split-mode, 9 split-note,
                      10 reserved (was bpm; tempo is global, not stored per preset),
                      11 used-flag (ARPSEQ_PRESET_USED_MAGIC = filled).
   SEQ preset bytes:  0..63 sequence[32][2] (even=pitch, odd=type),
                      64 length, 65 speed,
                      66 reserved (was transposeB; transpose is performance-only, not stored),
                      67 used-flag.
*/

#include <EEPROM.h>

#include "define.h"
#include "arp.h"
#include "ui_arp.h"
#include "seq.h"
#include "device.h"
#include "arpseq_presets.h"

/* Defined elsewhere; declared here so this TU does not depend on concatenation order. */
extern unsigned char ui_aOctave;                   // arp.ino
extern const unsigned char Default_ArpParameters[20][3]; // arp.ino (PROGMEM)
extern const unsigned char Default_ArpDemo[ARP_PRESET_DEMO_COUNT][10]; // arp.ino (PROGMEM)

static unsigned char arpseq_clamp(unsigned char value, unsigned char lo, unsigned char hi)
{
  if (value < lo)
    return lo;
  if (value > hi)
    return hi;
  return value;
}

static unsigned int arp_preset_addr(unsigned char slot)
{
  return (unsigned int)EEPROM_ARP_PRESET_BASE + (unsigned int)slot * ARP_PRESET_BYTES;
}

static unsigned int seq_preset_addr(unsigned char slot)
{
  return (unsigned int)EEPROM_SEQ_PRESET_BASE + (unsigned int)slot * SEQ_PRESET_BYTES;
}

unsigned char ArpSeqPreset_LastArpSlot(void)
{
  unsigned char slot = EEPROM.read(EEPROM_ARPSEQ_LAST_ARP);
  return (slot < ARP_PRESET_COUNT) ? slot : 0;
}

unsigned char ArpSeqPreset_LastSeqSlot(void)
{
  unsigned char slot = EEPROM.read(EEPROM_ARPSEQ_LAST_SEQ);
  return (slot < SEQ_PRESET_COUNT) ? slot : 0;
}

unsigned char ArpPreset_IsEmpty(unsigned char slot)
{
  if (slot >= ARP_PRESET_COUNT)
    return 1;
  return (EEPROM.read(arp_preset_addr(slot) + ARP_PRESET_USED_OFFSET) != ARPSEQ_PRESET_USED_MAGIC) ? 1 : 0;
}

unsigned char SeqPreset_IsEmpty(unsigned char slot)
{
  if (slot >= SEQ_PRESET_COUNT)
    return 1;
  return (EEPROM.read(seq_preset_addr(slot) + SEQ_PRESET_USED_OFFSET) != ARPSEQ_PRESET_USED_MAGIC) ? 1 : 0;
}

//////////////////////////////////////////////////////////////////////////////
// ARP preset load / save
//////////////////////////////////////////////////////////////////////////////
void ArpPreset_LoadToLive(unsigned char slot)
{
  if (slot >= ARP_PRESET_COUNT)
    slot = 0;

  /* Empty user slot holds no meaningful data: leave live ARP state untouched. */
  if (ArpPreset_IsEmpty(slot))
    return;

  unsigned int a = arp_preset_addr(slot);
  ui_aMotif      = arpseq_clamp(EEPROM.read(a + 0), 0, 9);
  arp_div_index  = arpseq_clamp(EEPROM.read(a + 1), 0, 13);
  ui_aMltp       = arpseq_clamp(EEPROM.read(a + 2), 1, 4);
  ui_aGate       = arpseq_clamp(EEPROM.read(a + 3), 0, 127);
  ui_aOctave     = arpseq_clamp(EEPROM.read(a + 4), 0, 3);
  /* byte 5 reserved: transpose is a performance-only control, not recalled by presets. */
  /* byte 6 reserved (legacy groove; swing is global ui_swing). */
  /* byte 7 reserved: N2D (send arp+seq notes to Core OUT) is a global coreMirrorFlags bit, not per preset. */
  /* bytes 8/9 reserved: split MODE and split NOTE are shared (ARP+SEQ) Setup controls stored
     per-patch (ArpParameters[device][5]/[6]), NOT per preset. Recalling them here made loading an
     ARP preset stomp the shared split and — via the mutual-exclusion enforcer running while SEQ was
     still active — cancel ARP activation. Left to the user / patch. */
  /* byte 10 reserved: tempo is a global performance parameter, not recalled here. */

  ui_aSpeedDivLimits();
  /* Keep the ArpParameters[device] bankstick mirror consistent with the new live state. Split mode
     is untouched here, so no mutual-exclusion re-enforce is needed (activation handles that). */
  ArpParameters_Store(device);

  EEPROM.update(EEPROM_ARPSEQ_LAST_ARP, slot);
}

void ArpPreset_SaveFromLive(unsigned char slot)
{
  if (slot >= ARP_PRESET_COUNT)
    slot = 0;

  unsigned int a = arp_preset_addr(slot);
  EEPROM.update(a + 0, ui_aMotif);
  EEPROM.update(a + 1, arp_div_index);
  EEPROM.update(a + 2, ui_aMltp);
  EEPROM.update(a + 3, ui_aGate);
  EEPROM.update(a + 4, ui_aOctave);
  EEPROM.update(a + 5, 0);                                   // reserved (transpose not stored)
  EEPROM.update(a + 6, 0); // reserved (swing is global ui_swing)
  EEPROM.update(a + 7, 0);                                   // reserved (N2D send is global in coreMirrorFlags)
  EEPROM.update(a + 8, 0);                                   // reserved (split MODE is per-patch/shared)
  EEPROM.update(a + 9, 0);                                   // reserved (split NOTE is per-patch/shared)
  EEPROM.update(a + 10, 0);                                  // reserved (no bpm)
  EEPROM.update(a + ARP_PRESET_USED_OFFSET, ARPSEQ_PRESET_USED_MAGIC);

  EEPROM.update(EEPROM_ARPSEQ_LAST_ARP, slot);
}

//////////////////////////////////////////////////////////////////////////////
// SEQ preset load / save
//////////////////////////////////////////////////////////////////////////////
void SeqPreset_LoadToLive(unsigned char slot)
{
  if (slot >= SEQ_PRESET_COUNT)
    slot = 0;

  /* Empty user slot holds no meaningful data: leave live SEQ state untouched. */
  if (SeqPreset_IsEmpty(slot))
    return;

  unsigned int a = seq_preset_addr(slot);
  for (unsigned char i = 0; i < 32; ++i)
  {
    sequence[i][0] = EEPROM.read(a + (unsigned int)(i * 2));
    sequence[i][1] = EEPROM.read(a + (unsigned int)(i * 2 + 1));
  }
  seqLength = arpseq_clamp(EEPROM.read(a + 64), 0, 32);
  seqSpeed  = arpseq_clamp(EEPROM.read(a + 65), 1, 96);
  /* byte 66 = play direction (SEQ_DIR_*). Legacy presets stored 0 here (reserved) = FWD, so they keep
     playing forward. Transpose stays performance-only (not recalled). */
  seqPlayDir = arpseq_clamp(EEPROM.read(a + 66), 0, SEQ_DIR_COUNT - 1);

  ArpParameters_Store(device); /* mirror seqLength/seqSpeed for bankstick round-trip */

  EEPROM.update(EEPROM_ARPSEQ_LAST_SEQ, slot);
}

void SeqPreset_SaveFromLive(unsigned char slot)
{
  if (slot >= SEQ_PRESET_COUNT)
    slot = 0;

  unsigned int a = seq_preset_addr(slot);
  for (unsigned char i = 0; i < 32; ++i)
  {
    EEPROM.update(a + (unsigned int)(i * 2), sequence[i][0]);
    EEPROM.update(a + (unsigned int)(i * 2 + 1), sequence[i][1]);
  }
  EEPROM.update(a + 64, seqLength);
  EEPROM.update(a + 65, seqSpeed);
  EEPROM.update(a + 66, seqPlayDir);                         // play direction (transpose still not stored)
  EEPROM.update(a + SEQ_PRESET_USED_OFFSET, ARPSEQ_PRESET_USED_MAGIC);

  EEPROM.update(EEPROM_ARPSEQ_LAST_SEQ, slot);
}

//////////////////////////////////////////////////////////////////////////////
// Factory init (only when magic is absent)
//////////////////////////////////////////////////////////////////////////////
static void ArpSeqPreset_WriteEmptyArp(unsigned char slot)
{
  unsigned int a = arp_preset_addr(slot);
  for (unsigned char b = 0; b < ARP_PRESET_BYTES; ++b)
    EEPROM.update(a + b, 0);            // used-flag byte 11 = 0 -> empty
}

static void ArpSeqPreset_WriteEmptySeq(unsigned char slot)
{
  unsigned int a = seq_preset_addr(slot);
  for (unsigned char b = 0; b < SEQ_PRESET_BYTES; ++b)
    EEPROM.update(a + b, 0);            // used-flag byte 67 = 0 -> empty
}

static void ArpSeqPreset_WriteFactoryDefaults(void)
{
  /* ARP slots 0..7: factory demos (filled). 8..15: user (empty). */
  for (unsigned char slot = 0; slot < ARP_PRESET_COUNT; ++slot)
  {
    if (slot >= ARP_PRESET_DEMO_COUNT)
    {
      ArpSeqPreset_WriteEmptyArp(slot);
      continue;
    }

    unsigned int a = arp_preset_addr(slot);
    EEPROM.update(a + 0, pgm_read_byte_near(&Default_ArpDemo[slot][0])); // motif
    EEPROM.update(a + 1, pgm_read_byte_near(&Default_ArpDemo[slot][1])); // div index
    EEPROM.update(a + 2, pgm_read_byte_near(&Default_ArpDemo[slot][2])); // mltp
    EEPROM.update(a + 3, pgm_read_byte_near(&Default_ArpDemo[slot][3])); // gate
    EEPROM.update(a + 4, pgm_read_byte_near(&Default_ArpDemo[slot][4])); // octave
    EEPROM.update(a + 5, 0);                                             // reserved (transpose not stored)
    EEPROM.update(a + 6, 0); // reserved (swing is global ui_swing)
    EEPROM.update(a + 7, 0);                                             // reserved (N2D send is global in coreMirrorFlags)
    EEPROM.update(a + 8, 0);                                             // reserved (split MODE is per-patch/shared)
    EEPROM.update(a + 9, 0);                                             // reserved (split NOTE is per-patch/shared)
    EEPROM.update(a + 10, 0);                                            // reserved (no bpm)
    EEPROM.update(a + ARP_PRESET_USED_OFFSET, ARPSEQ_PRESET_USED_MAGIC);
  }

  /* SEQ slots 0..7: demos seeded from Default_Sequence rows 2..9 (encoder patterns 3..10).
     8..15: user (empty). */
  for (unsigned char slot = 0; slot < SEQ_PRESET_COUNT; ++slot)
  {
    if (slot >= SEQ_PRESET_DEMO_COUNT)
    {
      ArpSeqPreset_WriteEmptySeq(slot);
      continue;
    }

    unsigned char row = slot + 2; // rows 0..1 are basic scales; 2..9 are musical demos
    unsigned int a = seq_preset_addr(slot);
    for (unsigned char i = 0; i < 32; ++i)
    {
      EEPROM.update(a + (unsigned int)(i * 2),
                    pgm_read_byte_near(&Default_Sequence[row][i][0]));
      EEPROM.update(a + (unsigned int)(i * 2 + 1),
                    pgm_read_byte_near(&Default_Sequence[row][i][1]));
    }
    EEPROM.update(a + 64, 32);        // full 32-step factory pattern
    EEPROM.update(a + 65, 3);         // seqSpeed default: raw 3 = 1/16 (step = 2*3 = 6 ticks @ 24 PPQN)
    EEPROM.update(a + 66, SEQ_DIR_FWD); // play direction (transpose still not stored)
    EEPROM.update(a + SEQ_PRESET_USED_OFFSET, ARPSEQ_PRESET_USED_MAGIC);
  }

  EEPROM.update(EEPROM_ARPSEQ_LAST_ARP, 0);
  EEPROM.update(EEPROM_ARPSEQ_LAST_SEQ, 0);
  EEPROM.update(EEPROM_ARPSEQ_PRESET_MAGIC, ARPSEQ_PRESET_EEPROM_MAGIC);
}

void ArpSeqPreset_InitEepromIfNeeded(void)
{
  if (EEPROM.read(EEPROM_ARPSEQ_PRESET_MAGIC) == ARPSEQ_PRESET_EEPROM_MAGIC)
    return;
  ArpSeqPreset_WriteFactoryDefaults();
}

void ArpSeqPreset_BootRecall(void)
{
  ArpSeqPreset_InitEepromIfNeeded();
  ArpPreset_LoadToLive(ArpSeqPreset_LastArpSlot());
  SeqPreset_LoadToLive(ArpSeqPreset_LastSeqSlot());
}
