/*
   Chord memory (Alpha Juno style): CHORD_SLOT_COUNT stored slots + CHORDS_MEM0 off state.
   Pitch intervals and velocity are saved per slot.
*/
#include "Midi.h"
#include "device.h"
#include "chords.h"
#include "define.h"
#include "arp.h"
#include <EEPROM.h>

unsigned char chordsMemoArray[CHORD_SLOT_COUNT][6][2]; // chord slots: pitch + velocity per note
unsigned char currentChords; // cm1..cm4
bool learningChord;
static unsigned char chordSize[CHORD_SLOT_COUNT]; // note count per slot; index chordmem - 1
static unsigned char chordPosition;
static bool chordLearnSavePending;
static unsigned char chordLearnSaveSlot;
static unsigned char chordLearnKeysHeld;

#define CHORD_EEPROM_SLOT_BYTES 13u
#define CHORD_HELD_TRIGGER_MAX 16u

struct ChordHeldTrigger_t
{
  unsigned char pitch;
  unsigned char velocity;
  unsigned char mem;
};

static ChordHeldTrigger_t chordHeldTriggers[CHORD_HELD_TRIGGER_MAX];
static unsigned char chordHeldTriggerCount;

static unsigned char Chord_ClampMidiPitch(int pitch)
{
  if (pitch < 0)
    return 0;
  if (pitch > 127)
    return 127;
  return (unsigned char)pitch;
}

static void ChordLearn_FinalizeSlot(unsigned char chordSlotIndex)
{
  unsigned char noteIndex;

  for (unsigned char sortIndex = 0; sortIndex < chordSize[chordSlotIndex]; ++sortIndex)
  {
    for (unsigned char compareIndex = sortIndex + 1; compareIndex < chordSize[chordSlotIndex]; ++compareIndex)
    {
      if (chordsMemoArray[chordSlotIndex][sortIndex][0] > chordsMemoArray[chordSlotIndex][compareIndex][0])
      {
        chordsMemoArray[chordSlotIndex][sortIndex][0] ^= chordsMemoArray[chordSlotIndex][compareIndex][0];
        chordsMemoArray[chordSlotIndex][sortIndex][1] ^= chordsMemoArray[chordSlotIndex][compareIndex][1];
        chordsMemoArray[chordSlotIndex][compareIndex][0] ^= chordsMemoArray[chordSlotIndex][sortIndex][0];
        chordsMemoArray[chordSlotIndex][compareIndex][1] ^= chordsMemoArray[chordSlotIndex][sortIndex][1];
        chordsMemoArray[chordSlotIndex][sortIndex][0] ^= chordsMemoArray[chordSlotIndex][compareIndex][0];
        chordsMemoArray[chordSlotIndex][sortIndex][1] ^= chordsMemoArray[chordSlotIndex][compareIndex][1];
      }
    }
  }

  if (chordSize[chordSlotIndex] > 0)
  {
    unsigned char rootPitch = chordsMemoArray[chordSlotIndex][0][0];
    for (noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
      chordsMemoArray[chordSlotIndex][noteIndex][0] -= rootPitch;
  }

  chordPosition = 0;
  chordLearnSaveSlot = chordSlotIndex;
  chordLearnSavePending = true;
}

static unsigned char ChordEepromSlotAddress(unsigned char slotIndex)
{
  return (unsigned char)(EEPROM_CHORD_BASE + slotIndex * CHORD_EEPROM_SLOT_BYTES);
}

static void ChordHeld_Register(unsigned char pitch, unsigned char velocity, unsigned char chordmem)
{
  unsigned char index;

  for (index = 0; index < chordHeldTriggerCount; ++index)
  {
    if (chordHeldTriggers[index].pitch == pitch)
    {
      chordHeldTriggers[index].velocity = velocity;
      chordHeldTriggers[index].mem = chordmem;
      return;
    }
  }

  if (chordHeldTriggerCount >= CHORD_HELD_TRIGGER_MAX)
    return;

  chordHeldTriggers[chordHeldTriggerCount].pitch = pitch;
  chordHeldTriggers[chordHeldTriggerCount].velocity = velocity;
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

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM4)
    return;

  slotIndex = chordmem - 1;
  chordPosition = 0;
  chordSize[slotIndex] = 0;
  chordLearnKeysHeld = 0;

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

  for (slotIndex = 0; slotIndex < CHORD_SLOT_COUNT; ++slotIndex)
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

  for (slotIndex = 0; slotIndex < CHORD_SLOT_COUNT; ++slotIndex)
  {
    for (noteIndex = 0; noteIndex < 6; ++noteIndex)
    {
      chordsMemoArray[slotIndex][noteIndex][0] = 0;
      chordsMemoArray[slotIndex][noteIndex][1] = 0;
    }
  }

  for (slotIndex = 0; slotIndex < CHORD_SLOT_COUNT; ++slotIndex)
    chordSize[slotIndex] = 0;

  chordPosition = 0;
  chordLearnSavePending = false;
  learningChord = false;
  chordLearnKeysHeld = 0;
  chordHeldTriggerCount = 0;
}

void ChordLearn_Cancel(void)
{
  if (currentChords >= CHORDS_MEM1 && currentChords <= CHORDS_MEM4)
    ChordLearn_ResetWriter(currentChords);
  else
    chordLearnKeysHeld = 0;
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
bool LEARN_CHORD(byte pitch, byte velocity, byte channel, unsigned char chordmem, bool status)
{
  unsigned char chordSlotIndex;

  if (chordPosition >= 6)
    chordPosition = 0; // cyclic rule

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM4)
    return false;

  chordSlotIndex = chordmem - 1;

  if (channel == MIDI_CHANNEL && status == OFF)
  {
    if (chordLearnKeysHeld > 0)
      --chordLearnKeysHeld;

    if (chordLearnKeysHeld != 0)
      return false;

    ChordLearn_FinalizeSlot(chordSlotIndex);
#if DEBUG_CHORDM
    Serial.print(F("learn complete /chordPosition = ")); Serial.println(chordPosition, DEC);
#endif
    return true;
  }

  if (channel == MIDI_CHANNEL && status == ON)
  {
    if (chordLearnKeysHeld < 255)
      ++chordLearnKeysHeld;

    chordsMemoArray[chordSlotIndex][chordPosition][0] = pitch;
    chordsMemoArray[chordSlotIndex][chordPosition][1] = velocity;

#if DEBUG_CHORDM
    Serial.print(F("cm")); Serial.print(chordmem, DEC); Serial.print(F(" ")); Serial.print(F("/chordPosition = ")); Serial.print(chordPosition, DEC); Serial.print(F(" ")); Serial.print(F("/pitch = ")); Serial.print(chordsMemoArray[chordSlotIndex][chordPosition][0], DEC); Serial.print(F(" ")); Serial.print(F("/velocity = ")); Serial.println(chordsMemoArray[chordSlotIndex][chordPosition][1], DEC);
#endif

    ++chordPosition;
    chordSize[chordSlotIndex] = chordPosition;

#if DEBUG_CHORDM
    Serial.print(F("chordSize[")); Serial.print(chordmem, DEC); Serial.print(F("] = ")); Serial.println(chordSize[chordSlotIndex], DEC);
#endif
  }

  return false;
}

///////////////////////////////////////////////////////////////////
// playing chords : noteOn & noteOff !
///////////////////////////////////////////////////////////////////
static void Chord_SendVoicing(byte pitch, byte velocity, byte channel, unsigned char chordmem, unsigned char noteType)
{
  unsigned char chordSlotIndex;

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM4)
    return;

  chordSlotIndex = chordmem - 1;

  switch (noteType) {
    case ON:
      if (arpRoutingEnabled && channel == MIDI_CHANNEL)
      {
        unsigned char holdKeysDownBefore = ARP_HoldKeysDownCountForChord();

        for (unsigned char noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
        {
          unsigned char chordPitch = Chord_ClampMidiPitch((int)pitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
          ARP_UpdateNoteStack(chordPitch, velocity, channel, 1);
        }
        ARP_UpdateTriggerState(pitch, velocity, channel, 1);
        ARP_ChordHoldAfterTriggerOn(holdKeysDownBefore);
      }
      else
      {
        for (unsigned char noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
        {
          unsigned char chordPitch = Chord_ClampMidiPitch((int)pitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
          MatrixDevice_SendNoteOn(device, chordPitch, velocity, channel);
        }
      }
      break;

    case OFF:
      if (arpRoutingEnabled && channel == MIDI_CHANNEL)
      {
        for (unsigned char noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
        {
          unsigned char chordPitch = Chord_ClampMidiPitch((int)pitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
          ARP_ChordReleasePitch(chordPitch);
        }
        ARP_UpdateTriggerState(pitch, velocity, channel, 0);
        ARP_ChordReleaseFinished();
        ARP_ChordHoldAfterTriggerReleased();
      }
      else
      {
        for (unsigned char noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
        {
          unsigned char chordPitch = Chord_ClampMidiPitch((int)pitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
          MatrixDevice_SendNoteOff(device, chordPitch, velocity, channel);
        }
      }
      break;

    default: break;
  }
}

void PLAY_CHORD(byte pitch, byte velocity, byte channel, unsigned char chordmem, unsigned char noteType)
{
  unsigned char chordSlotIndex;

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM4)
    return;

  chordSlotIndex = chordmem - 1;

  switch (noteType) {
    case ON:
      Chord_SendVoicing(pitch, velocity, channel, chordmem, ON);
      ChordHeld_Register(pitch, velocity, chordmem);

#if DEBUG_CHORDM
      //print played notes :
      Serial.println(F("played noteOn : "));
      for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) {
        Serial.print(F("noteOn  nbr")); Serial.print(i, DEC); Serial.print(F(" ")); Serial.print(F("/pitch = ")); Serial.print(pitch + chordsMemoArray[chordSlotIndex][i][0], DEC); Serial.print(F(" ")); Serial.print(F("/velo = ")); Serial.print(velocity, DEC); Serial.print(F(" ")); Serial.print(F("/channel = ")); Serial.println(channel, DEC);
      }
#endif
      break;

    case OFF:
      Chord_SendVoicing(pitch, velocity, channel, chordmem, OFF);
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

void ChordMemory_SetActive(unsigned char newChords)
{
  unsigned char previousChords;
  unsigned char heldCount;
  unsigned char heldIndex;
  ChordHeldTrigger_t heldSnapshot[CHORD_HELD_TRIGGER_MAX];

  if (newChords == currentChords)
    return;

  previousChords = currentChords;
  heldCount = chordHeldTriggerCount;
  for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    heldSnapshot[heldIndex] = chordHeldTriggers[heldIndex];

  learningChord = false;

  if (heldCount > 0 && previousChords != CHORDS_MEM0)
  {
    for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    {
      unsigned char releaseMem = heldSnapshot[heldIndex].mem;

      if (releaseMem < CHORDS_MEM1 || releaseMem > CHORDS_MEM4)
        releaseMem = previousChords;
      Chord_SendVoicing(heldSnapshot[heldIndex].pitch, heldSnapshot[heldIndex].velocity,
                        MIDI_CHANNEL, releaseMem, OFF);
    }
    chordHeldTriggerCount = 0;
  }

  currentChords = newChords;

  if (heldCount > 0 && newChords != CHORDS_MEM0)
  {
    for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
      PLAY_CHORD(heldSnapshot[heldIndex].pitch, heldSnapshot[heldIndex].velocity,
                 MIDI_CHANNEL, newChords, ON);
  }
}

void ChordMemory_ToggleSlot(unsigned char slotMem)
{
  if (slotMem < CHORDS_MEM1 || slotMem > CHORDS_MEM4)
    return;

  if (currentChords == slotMem)
    ChordMemory_SetActive(CHORDS_MEM0);
  else
    ChordMemory_SetActive(slotMem);
}
