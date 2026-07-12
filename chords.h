#ifndef CHORDS_H
#define CHORDS_H

#define CHORD_SLOT_COUNT 4
#define CHORDS_MEM0 0  /* inactive — not a stored slot (tap active slot to disable) */
#define CHORDS_MEM1 1
#define CHORDS_MEM2 2
#define CHORDS_MEM3 3
#define CHORDS_MEM4 4

extern unsigned char currentChords;
extern bool learningChord;

void initChords(void);
void CLEAN_CHORD(unsigned char chordmem);
bool LEARN_CHORD(byte pitch, byte velocity, byte channel, unsigned char chordmem, bool status);
void ChordLearn_Cancel(void);
void PLAY_CHORD(byte pitch, byte velocity, byte channel, unsigned char chordmem, unsigned char noteType);

void ChordLearn_ResetWriter(unsigned char chordmem);
void ChordEeprom_Load(void);
void ChordEeprom_ServicePendingSave(void);
void ChordMemory_SetActive(unsigned char newChords);
void ChordMemory_ToggleSlot(unsigned char slotMem);
void ChordMemory_OnArpHoldDisengaged(void);
void ChordMemory_OnArpRoutingEnabled(void);
void ChordMemory_OnArpRoutingDisabled(void);
void ChordMemory_OnSeqRoutingEnabled(void);
unsigned char ChordMemory_PhysicalTriggerCount(void);
unsigned char ChordMemory_HoldEngageKeyCount(unsigned char arpStackNoteCount);

#endif
