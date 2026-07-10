#ifndef ARPSEQ_PRESETS_H
#define ARPSEQ_PRESETS_H

/* Global, patch-independent ARP/SEQ performance presets stored in internal EEPROM.
   The active (live) state is the ui_* / sequence[] globals; presets are only touched
   on explicit LOAD/SAVE and on boot recall (preset-centric workflow). */

/* Write factory presets when the EEPROM magic is absent (virgin / after FORMAT). */
void ArpSeqPreset_InitEepromIfNeeded(void);

/* Boot: load the last-used ARP and SEQ presets into the live state. */
void ArpSeqPreset_BootRecall(void);

void ArpPreset_LoadToLive(unsigned char slot);
void ArpPreset_SaveFromLive(unsigned char slot);
void SeqPreset_LoadToLive(unsigned char slot);
void SeqPreset_SaveFromLive(unsigned char slot);

unsigned char ArpSeqPreset_LastArpSlot(void);
unsigned char ArpSeqPreset_LastSeqSlot(void);

/* Empty = the per-slot used flag is not ARPSEQ_PRESET_USED_MAGIC (user slots before first save). */
unsigned char ArpPreset_IsEmpty(unsigned char slot);
unsigned char SeqPreset_IsEmpty(unsigned char slot);

#endif
