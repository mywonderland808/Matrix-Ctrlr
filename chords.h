#ifndef CHORDS_H
#define CHORDS_H

#define CHORDS_MEM0 0
#define CHORDS_MEM1 1
#define CHORDS_MEM2 2
#define CHORDS_MEM3 3

extern unsigned char currentChords;
extern bool learningChord;

void initChords(void);
void CLEAN_CHORD(unsigned char chordmem);
void LEARN_CHORD(byte pitch, byte velocity, byte channel, unsigned char chordmem, bool status);
void PLAY_CHORD(byte pitch, byte velocity, byte channel, unsigned char chordmem, unsigned char noteType);

void ChordLearn_ResetWriter(unsigned char chordmem);
void ChordEeprom_Load(void);
void ChordEeprom_ServicePendingSave(void);
void ChordMemory_SetActive(unsigned char newChords);
void ChordMemory_ToggleSlot(unsigned char slotMem);

#endif
