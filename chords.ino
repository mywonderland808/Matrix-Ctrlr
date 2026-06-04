/*
   chords memory functinn based on Alpha Juno
   3 memories available, picth & velocity are saved

*/
#include "Midi.h"
#include "device.h"
#include "chords.h"
#include "define.h"
#include <EEPROM.h>

unsigned char defaultChord[6][2] = {
  {0, 100}, // C
  {2, 80},  // D
  {4, 120}, // E
  {5, 100}, // F
  {7, 80},  // G
  {9, 120}, // A
};
unsigned char chordsMemoArray[3][6][2]; // 3 memories of 6 notes chords including pitch and velocity
unsigned char currentChords; // cm1, cm2, cm3
bool learningChord;
static unsigned char chordSize[3]; // note count per slot; index with chordmem - 1 (chordmem is CHORDS_MEM1..3)
static unsigned char chordPosition;
static bool chordLearnSavePending;
static unsigned char chordLearnSaveSlot;

#define CHORD_EEPROM_SLOT_BYTES 13u
#define CHORD_HELD_TRIGGER_MAX 16u

struct ChordHeldTrigger_t
{
  unsigned char pitch;
  unsigned char mem;
};

static ChordHeldTrigger_t chordHeldTriggers[CHORD_HELD_TRIGGER_MAX];
static unsigned char chordHeldTriggerCount;

static unsigned char ChordEepromSlotAddress(unsigned char slotIndex)
{
  return (unsigned char)(EEPROM_CHORD_BASE + slotIndex * CHORD_EEPROM_SLOT_BYTES);
}

static void ChordHeld_Register(unsigned char pitch, unsigned char chordmem)
{
  unsigned char index;

  for (index = 0; index < chordHeldTriggerCount; ++index)
  {
    if (chordHeldTriggers[index].pitch == pitch)
    {
      chordHeldTriggers[index].mem = chordmem;
      return;
    }
  }

  if (chordHeldTriggerCount >= CHORD_HELD_TRIGGER_MAX)
    return;

  chordHeldTriggers[chordHeldTriggerCount].pitch = pitch;
  chordHeldTriggers[chordHeldTriggerCount].mem = chordmem;
  ++chordHeldTriggerCount;
}

static void ChordHeld_Unregister(unsigned char pitch)
{
  unsigned char index;

  for (index = 0; index < chordHeldTriggerCount; ++index)
  {
    if (chordHeldTriggers[index].pitch != pitch)
      continue;

    --chordHeldTriggerCount;
    chordHeldTriggers[index] = chordHeldTriggers[chordHeldTriggerCount];
    return;
  }
}

void ChordLearn_ResetWriter(unsigned char chordmem)
{
  unsigned char slotIndex;
  unsigned char noteIndex;

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM3)
    return;

  slotIndex = chordmem - 1;
  chordPosition = 0;
  chordSize[slotIndex] = 0;

  for (noteIndex = 0; noteIndex < 6; ++noteIndex)
  {
    chordsMemoArray[slotIndex][noteIndex][0] = 0;
    chordsMemoArray[slotIndex][noteIndex][1] = 0;
  }
}

void ChordEeprom_Load(void)
{
  unsigned char slotIndex;
  unsigned char noteIndex;
  unsigned char slotAddress;
  unsigned char noteCount;

  unsigned char magic = EEPROM.read(EEPROM_CHORD_MAGIC);
  if (magic != CHORD_EEPROM_MAGIC && magic != CHORD_EEPROM_MAGIC_LEGACY)
    return;

  for (slotIndex = 0; slotIndex < 3; ++slotIndex)
  {
    slotAddress = ChordEepromSlotAddress(slotIndex);
    noteCount = EEPROM.read(slotAddress);
    if (noteCount > 6)
      noteCount = 0;

    chordSize[slotIndex] = noteCount;

    for (noteIndex = 0; noteIndex < 6; ++noteIndex)
    {
      chordsMemoArray[slotIndex][noteIndex][0] = EEPROM.read(slotAddress + 1 + noteIndex);
      chordsMemoArray[slotIndex][noteIndex][1] = EEPROM.read(slotAddress + 7 + noteIndex);
    }

    /* Legacy 0x43 stored note-60; convert to semitone offsets from lowest. */
    if (magic == CHORD_EEPROM_MAGIC_LEGACY && noteCount > 0)
    {
      unsigned char rootPitch = chordsMemoArray[slotIndex][0][0];
      for (noteIndex = 0; noteIndex < noteCount; ++noteIndex)
        chordsMemoArray[slotIndex][noteIndex][0] -= rootPitch;
    }
  }

  if (magic == CHORD_EEPROM_MAGIC_LEGACY)
    EEPROM.update(EEPROM_CHORD_MAGIC, CHORD_EEPROM_MAGIC);
}

void ChordEeprom_ServicePendingSave(void)
{
  unsigned char slotIndex;
  unsigned char noteIndex;
  unsigned char slotAddress;
  unsigned char noteCount;

  if (!chordLearnSavePending)
    return;

  chordLearnSavePending = false;
  slotIndex = chordLearnSaveSlot;
  noteCount = chordSize[slotIndex];
  slotAddress = ChordEepromSlotAddress(slotIndex);

  if (EEPROM.read(EEPROM_CHORD_MAGIC) != CHORD_EEPROM_MAGIC)
    EEPROM.update(EEPROM_CHORD_MAGIC, CHORD_EEPROM_MAGIC);

  EEPROM.update(slotAddress, noteCount);

  for (noteIndex = 0; noteIndex < 6; ++noteIndex)
  {
    EEPROM.update(slotAddress + 1 + noteIndex, chordsMemoArray[slotIndex][noteIndex][0]);
    EEPROM.update(slotAddress + 7 + noteIndex, chordsMemoArray[slotIndex][noteIndex][1]);
  }
}

///////////////////////////////////////////////////////////////////
// initialisation of chords
///////////////////////////////////////////////////////////////////
void initChords(void)
{
  unsigned char slotIndex;
  unsigned char noteIndex;

  for (slotIndex = 0; slotIndex < 3; ++slotIndex)
  {
    for (noteIndex = 0; noteIndex < 6; ++noteIndex)
    {
      chordsMemoArray[slotIndex][noteIndex][0] = 0;
      chordsMemoArray[slotIndex][noteIndex][1] = 0;
    }
  }

  for (slotIndex = 0; slotIndex < 3; ++slotIndex)
    chordSize[slotIndex] = 0;

  chordPosition = 0;
  chordLearnSavePending = false;
  learningChord = false;
  chordHeldTriggerCount = 0;
}

///////////////////////////////////////////////////////////////////
// status
///////////////////////////////////////////////////////////////////
bool learnChord(bool state)
{
  // active ON when KEY1 is pressed and OFF on first noteOff received
  // used by display to show learn state

  return state;
}

///////////////////////////////////////////////////////////////////
// empty chords
///////////////////////////////////////////////////////////////////
void CLEAN_CHORD(unsigned char chordmem)
{
  ChordLearn_ResetWriter(chordmem);
}

///////////////////////////////////////////////////////////////////
// populate chords
///////////////////////////////////////////////////////////////////
void LEARN_CHORD(byte pitch, byte velocity, byte channel, unsigned char chordmem, bool status)
{
  unsigned char chordSlotIndex;

  if (chordPosition >= 6)
    chordPosition = 0; // cyclic rule

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM3)
    return;

  chordSlotIndex = chordmem - 1;

  // status Off :
  if (channel == MIDI_CHANNEL && status == OFF) {
    // all notes have been received, then, order the stack http://www.vipan.com/htdocs/bitwisehelp.html (faster, no swaptmp)
    for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) {
      for (unsigned char j = i + 1; j < chordSize[chordSlotIndex]; j++) {
        if (chordsMemoArray[chordSlotIndex][i][0] > chordsMemoArray[chordSlotIndex][j][0]) { // from lowest to highest
          chordsMemoArray[chordSlotIndex][i][0] ^= chordsMemoArray[chordSlotIndex][j][0];
          chordsMemoArray[chordSlotIndex][i][1] ^= chordsMemoArray[chordSlotIndex][j][1];

          chordsMemoArray[chordSlotIndex][j][0] ^= chordsMemoArray[chordSlotIndex][i][0];
          chordsMemoArray[chordSlotIndex][j][1] ^= chordsMemoArray[chordSlotIndex][i][1];

          chordsMemoArray[chordSlotIndex][i][0] ^= chordsMemoArray[chordSlotIndex][j][0];
          chordsMemoArray[chordSlotIndex][i][1] ^= chordsMemoArray[chordSlotIndex][j][1];
        }
      }
    }
#if DEBUG_CHORDM
    Serial.println(F("sorted chordsMemoArray[] : "));
    for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) {
      Serial.print(F("cm")); Serial.print(chordmem, DEC); Serial.print(F(" ")); Serial.print(F("/chordPosition = ")); Serial.print(i, DEC); Serial.print(F(" ")); Serial.print(F("/pitch = ")); Serial.print(chordsMemoArray[chordSlotIndex][i][0], DEC); Serial.print(F(" ")); Serial.print(F("/velocity = ")); Serial.println(chordsMemoArray[chordSlotIndex][i][1], DEC);
    }
#endif

    /* Semitone offsets from lowest note; PLAY_CHORD adds trigger pitch (Juno-style). */
    if (chordSize[chordSlotIndex] > 0)
    {
      unsigned char rootPitch = chordsMemoArray[chordSlotIndex][0][0];
      for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++)
        chordsMemoArray[chordSlotIndex][i][0] -= rootPitch;
    }

#if DEBUG_CHORDM
    Serial.println(F("sorted chordsMemoArray[] -> intervals : "));
    for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) {
      Serial.print(F("cm")); Serial.print(chordmem, DEC); Serial.print(F(" ")); Serial.print(F("/chordPosition = ")); Serial.print(i, DEC); Serial.print(F(" ")); Serial.print(F("/pitch = ")); Serial.print(chordsMemoArray[chordSlotIndex][i][0], DEC); Serial.print(F(" ")); Serial.print(F("/velocity = ")); Serial.println(chordsMemoArray[chordSlotIndex][i][1], DEC);
    }
#endif

    chordPosition = 0;
    chordLearnSaveSlot = chordSlotIndex;
    chordLearnSavePending = true;
#if DEBUG_CHORDM
    Serial.print(F("reset for next time by a noteOff msg /chordPosition = ")); Serial.println(chordPosition, DEC);
#endif

  }

  // status On :
  if (channel == MIDI_CHANNEL && status == ON) {
    chordsMemoArray[chordSlotIndex][chordPosition][0] = pitch;
    chordsMemoArray[chordSlotIndex][chordPosition][1] = velocity;

#if DEBUG_CHORDM
    Serial.print(F("cm")); Serial.print(chordmem, DEC); Serial.print(F(" ")); Serial.print(F("/chordPosition = ")); Serial.print(chordPosition, DEC); Serial.print(F(" ")); Serial.print(F("/pitch = ")); Serial.print(chordsMemoArray[chordSlotIndex][chordPosition][0], DEC); Serial.print(F(" ")); Serial.print(F("/velocity = ")); Serial.println(chordsMemoArray[chordSlotIndex][chordPosition][1], DEC);
#endif

    chordPosition++; // increment for next time
    chordSize[chordSlotIndex] = chordPosition;

#if DEBUG_CHORDM
    Serial.print(F("chordSize[")); Serial.print(chordmem, DEC); Serial.print(F("] = ")); Serial.println(chordSize[chordSlotIndex], DEC);
    Serial.print(F("chordPosition = ")); Serial.println(chordPosition, DEC);
#endif
  }


}

///////////////////////////////////////////////////////////////////
// playing chords : noteOn & noteOff !
///////////////////////////////////////////////////////////////////
void PLAY_CHORD(byte pitch, byte velocity, byte channel, unsigned char chordmem, unsigned char noteType)
{
  unsigned char chordSlotIndex;

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM3)
    return;

  chordSlotIndex = chordmem - 1;

  switch (noteType) {
    case ON:
      for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) {
        MatrixDevice_SendNoteOn(device, pitch + chordsMemoArray[chordSlotIndex][i][0], velocity, channel);
      }
      ChordHeld_Register(pitch, chordmem);

#if DEBUG_CHORDM
      //print played notes :
      Serial.println(F("played noteOn : "));
      for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) {
        Serial.print(F("noteOn  nbr")); Serial.print(i, DEC); Serial.print(F(" ")); Serial.print(F("/pitch = ")); Serial.print(pitch + chordsMemoArray[chordSlotIndex][i][0], DEC); Serial.print(F(" ")); Serial.print(F("/velo = ")); Serial.print(velocity, DEC); Serial.print(F(" ")); Serial.print(F("/channel = ")); Serial.println(channel, DEC);
      }
#endif
      break;

    case OFF:
      for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) {
        MatrixDevice_SendNoteOff(device, pitch + chordsMemoArray[chordSlotIndex][i][0], velocity, channel);
      }
      ChordHeld_Unregister(pitch);

#if DEBUG_CHORDM
      //print played notes :
      Serial.println(F("played noteOff : "));
      for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) { //(sizeof chordsMemoArray / sizeof * chordsMemoArray) - 2
        Serial.print(F("noteOff nbr")); Serial.print(i, DEC); Serial.print(F(" ")); Serial.print(F("/pitch = ")); Serial.print(pitch + chordsMemoArray[chordSlotIndex][i][0], DEC); Serial.print(F(" ")); Serial.print(F("/velo = ")); Serial.print(velocity, DEC); Serial.print(F(" ")); Serial.print(F("/channel = ")); Serial.println(channel, DEC);
      }
#endif
      break;

    default: break;
  }
}

static void ChordHeld_ReleaseAll(void)
{
  unsigned char releasesRemaining = chordHeldTriggerCount;

  while (releasesRemaining > 0)
  {
    unsigned char pitch = chordHeldTriggers[0].pitch;
    unsigned char mem = chordHeldTriggers[0].mem;
    PLAY_CHORD(pitch, 0, MIDI_CHANNEL, mem, OFF);
    --releasesRemaining;
  }
}

void ChordMemory_SetActive(unsigned char newChords)
{
  if (newChords == currentChords)
    return;

  ChordHeld_ReleaseAll();
  learningChord = false;
  currentChords = newChords;
}

void ChordMemory_ToggleSlot(unsigned char slotMem)
{
  if (slotMem < CHORDS_MEM1 || slotMem > CHORDS_MEM3)
    return;

  if (currentChords == slotMem)
    ChordMemory_SetActive(CHORDS_MEM0);
  else
    ChordMemory_SetActive(slotMem);
}
