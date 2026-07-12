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
  {
    for (index = 0; index + 1 < CHORD_HELD_TRIGGER_MAX; ++index)
      chordHeldTriggers[index] = chordHeldTriggers[index + 1];
    chordHeldTriggerCount = CHORD_HELD_TRIGGER_MAX - 1;
  }

  chordHeldTriggers[chordHeldTriggerCount].pitch = pitch;
  chordHeldTriggers[chordHeldTriggerCount].velocity = velocity;
  chordHeldTriggers[chordHeldTriggerCount].mem = chordmem;
  ++chordHeldTriggerCount;
}

static void ChordHeld_ClearAll(void)
{
  chordHeldTriggerCount = 0;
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

static unsigned char ChordHeld_ResolveMem(unsigned char chordmem, unsigned char fallbackMem)
{
  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM4)
    return fallbackMem;
  return chordmem;
}

static void Chord_ArpRemoveVoicing(unsigned char rootPitch, unsigned char chordmem);
static void Chord_DirectVoicingOff(unsigned char rootPitch, unsigned char velocity, unsigned char channel, unsigned char chordmem);
static void Chord_DirectVoicingOn(unsigned char rootPitch, unsigned char velocity, unsigned char channel, unsigned char chordmem);

void ChordMemory_OnArpHoldDisengaged(void)
{
  unsigned char heldIndex;
  unsigned char chordmem;
  unsigned char releaseCount = chordHeldTriggerCount;

  if (releaseCount == 0 && currentChords == CHORDS_MEM0)
    return;

  for (heldIndex = 0; heldIndex < releaseCount; ++heldIndex)
  {
    chordmem = ChordHeld_ResolveMem(chordHeldTriggers[heldIndex].mem, currentChords);
    Chord_DirectVoicingOff(chordHeldTriggers[heldIndex].pitch,
                           chordHeldTriggers[heldIndex].velocity, MIDI_CHANNEL, chordmem);
    Chord_ArpRemoveVoicing(chordHeldTriggers[heldIndex].pitch, chordmem);
  }

  ChordHeld_ClearAll();
  ARP_ClearPendingLatch();
  ARP_ChordReleaseFinished();
  ARP_KillLastPlayedNote();
}

unsigned char ChordMemory_PhysicalTriggerCount(void)
{
  return chordHeldTriggerCount;
}

unsigned char ChordMemory_HoldEngageKeyCount(unsigned char arpStackNoteCount)
{
  if (currentChords != CHORDS_MEM0 && arpStackNoteCount > 0)
  {
    if (chordHeldTriggerCount > 0)
      return chordHeldTriggerCount;
    return 1;
  }
  return arpStackNoteCount;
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

        if (ARP_HoldMechanismActive() && ARP_HoldAwaitingNewChord())
          ChordHeld_ClearAll();

        for (unsigned char noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
        {
          unsigned char chordPitch = Chord_ClampMidiPitch((int)pitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
          ARP_UpdateNoteStack(chordPitch, velocity, channel, 1);
        }
        ARP_UpdateTriggerState(pitch, velocity, channel, 1);
        ARP_ChordHoldAfterTriggerOn(holdKeysDownBefore);
      }
      else
        Chord_DirectVoicingOn(pitch, velocity, channel, chordmem);
      break;

    case OFF:
      if (arpRoutingEnabled && channel == MIDI_CHANNEL)
      {
        if (ARP_HoldMechanismActive())
        {
          for (unsigned char noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
          {
            unsigned char chordPitch = Chord_ClampMidiPitch((int)pitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
            ARP_CaptureLatchNoteOff(chordPitch, velocity, channel);
          }
          ARP_UpdateTriggerState(pitch, velocity, channel, 0);
          ARP_ChordHoldAfterTriggerReleased();
        }
        else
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
      }
      else
        Chord_DirectVoicingOff(pitch, velocity, channel, chordmem);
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
      if (!(arpRoutingEnabled && ARP_HoldMechanismActive()))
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

static void Chord_DirectVoicingOff(unsigned char rootPitch, unsigned char velocity, unsigned char channel, unsigned char chordmem)
{
  unsigned char chordSlotIndex = chordmem - 1;
  unsigned char noteIndex;

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM4)
    return;

  for (noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
  {
    unsigned char chordPitch = Chord_ClampMidiPitch((int)rootPitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
    MatrixDevice_SendNoteOff(device, chordPitch, velocity, channel);
  }
}

static void Chord_DirectVoicingOn(unsigned char rootPitch, unsigned char velocity, unsigned char channel, unsigned char chordmem)
{
  unsigned char chordSlotIndex = chordmem - 1;
  unsigned char noteIndex;

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM4)
    return;

  for (noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
  {
    unsigned char chordPitch = Chord_ClampMidiPitch((int)rootPitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
    MatrixDevice_SendNoteOn(device, chordPitch, velocity, channel);
  }
}

static void Chord_ArpRemoveVoicing(unsigned char rootPitch, unsigned char chordmem)
{
  unsigned char chordSlotIndex = chordmem - 1;
  unsigned char noteIndex;

  for (noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
  {
    unsigned char chordPitch = Chord_ClampMidiPitch((int)rootPitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
    ARP_ChordReleasePitch(chordPitch);
  }
}

static void Chord_ArpAddVoicing(unsigned char rootPitch, unsigned char velocity, unsigned char chordmem)
{
  unsigned char chordSlotIndex = chordmem - 1;
  unsigned char noteIndex;

  for (noteIndex = 0; noteIndex < chordSize[chordSlotIndex]; ++noteIndex)
  {
    unsigned char chordPitch = Chord_ClampMidiPitch((int)rootPitch + chordsMemoArray[chordSlotIndex][noteIndex][0]);
    ARP_ChordStackAddPitch(chordPitch, velocity);
  }
}

void ChordMemory_OnArpRoutingEnabled(void)
{
  unsigned char heldIndex;
  unsigned char heldCount;
  unsigned char chordmem;
  ChordHeldTrigger_t heldSnapshot[CHORD_HELD_TRIGGER_MAX];

  if (currentChords == CHORDS_MEM0 || chordHeldTriggerCount == 0)
    return;

  heldCount = chordHeldTriggerCount;
  for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    heldSnapshot[heldIndex] = chordHeldTriggers[heldIndex];

  ARP_ClearPendingLatch();

  for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
  {
    chordmem = ChordHeld_ResolveMem(heldSnapshot[heldIndex].mem, currentChords);
    Chord_DirectVoicingOff(heldSnapshot[heldIndex].pitch,
                           heldSnapshot[heldIndex].velocity, MIDI_CHANNEL, chordmem);
  }

  for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
  {
    chordmem = ChordHeld_ResolveMem(heldSnapshot[heldIndex].mem, currentChords);
    Chord_ArpAddVoicing(heldSnapshot[heldIndex].pitch,
                        heldSnapshot[heldIndex].velocity, chordmem);
    ARP_UpdateTriggerState(heldSnapshot[heldIndex].pitch,
                           heldSnapshot[heldIndex].velocity, MIDI_CHANNEL, 1);
  }

  if (ARP_HoldMechanismActive())
  {
    if (ARP_HoldAwaitingNewChord())
      ARP_ChordPreserveHoldKeysDown(0);
    else
      ARP_ChordPreserveHoldKeysDown(heldCount);
  }
}

void ChordMemory_OnArpRoutingDisabled(void)
{
  unsigned char heldIndex;
  unsigned char heldCount;
  unsigned char chordmem;
  unsigned char restoreDirect;
  ChordHeldTrigger_t heldSnapshot[CHORD_HELD_TRIGGER_MAX];

  if (currentChords == CHORDS_MEM0 || chordHeldTriggerCount == 0)
    return;

  heldCount = chordHeldTriggerCount;
  for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    heldSnapshot[heldIndex] = chordHeldTriggers[heldIndex];

  ARP_ClearPendingLatch();

  /* Hold/latch disarm (F1 off clears hold next) must silence — not hand off to direct voicing. */
  restoreDirect = (unsigned char)(!ARP_HoldMechanismActive());

  for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
  {
    chordmem = ChordHeld_ResolveMem(heldSnapshot[heldIndex].mem, currentChords);
    Chord_DirectVoicingOff(heldSnapshot[heldIndex].pitch,
                           heldSnapshot[heldIndex].velocity, MIDI_CHANNEL, chordmem);
    Chord_ArpRemoveVoicing(heldSnapshot[heldIndex].pitch, chordmem);
    ARP_UpdateTriggerState(heldSnapshot[heldIndex].pitch,
                           heldSnapshot[heldIndex].velocity, MIDI_CHANNEL, 0);
  }

  ARP_ChordReleaseFinished();
  ARP_KillLastPlayedNote();

  if (restoreDirect)
  {
    for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    {
      chordmem = ChordHeld_ResolveMem(heldSnapshot[heldIndex].mem, currentChords);
      Chord_DirectVoicingOn(heldSnapshot[heldIndex].pitch,
                            heldSnapshot[heldIndex].velocity, MIDI_CHANNEL, chordmem);
    }
  }
}

void ChordMemory_OnSeqRoutingEnabled(void)
{
  unsigned char heldIndex;
  unsigned char heldCount;
  unsigned char chordmem;
  ChordHeldTrigger_t heldSnapshot[CHORD_HELD_TRIGGER_MAX];

  if (currentChords == CHORDS_MEM0 && chordHeldTriggerCount == 0)
    return;

  heldCount = chordHeldTriggerCount;
  for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    heldSnapshot[heldIndex] = chordHeldTriggers[heldIndex];

  learningChord = false;

  for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
  {
    chordmem = ChordHeld_ResolveMem(heldSnapshot[heldIndex].mem, currentChords);
    Chord_DirectVoicingOff(heldSnapshot[heldIndex].pitch,
                           heldSnapshot[heldIndex].velocity, MIDI_CHANNEL, chordmem);
    if (arpRoutingEnabled)
    {
      Chord_ArpRemoveVoicing(heldSnapshot[heldIndex].pitch, chordmem);
      ARP_UpdateTriggerState(heldSnapshot[heldIndex].pitch,
                             heldSnapshot[heldIndex].velocity, MIDI_CHANNEL, 0);
    }
  }

  if (arpRoutingEnabled)
  {
    ARP_ClearPendingLatch();
    ARP_ChordReleaseFinished();
    ARP_KillLastPlayedNote();
  }

  ChordHeld_ClearAll();
  currentChords = CHORDS_MEM0;
}

/* Keyboard hold-latch: one trigger root (last playArpTrigger or lowest stack pitch). */
static void Chord_ApplySlotToLatchedArpStack(unsigned char chordmem)
{
  unsigned char rootPitch = 0;
  unsigned char rootVelocity = 0;

  if (chordmem < CHORDS_MEM1 || chordmem > CHORDS_MEM4)
    return;
  if (!arpRoutingEnabled || !ARP_HoldMechanismActive())
    return;
  if (ARP_StackNoteCount() == 0 || chordSize[chordmem - 1] == 0)
    return;

  if (!ARP_LatchedStackTriggerRoot(&rootPitch, &rootVelocity))
    return;

  ARP_ClearPendingLatch();
  ARP_ClearNoteStackForHoldReplace();
  ARP_ChordPreserveHoldKeysDown(0);
  Chord_ArpAddVoicing(rootPitch, rootVelocity, chordmem);
  ChordHeld_Register(rootPitch, rootVelocity, chordmem);
  ARP_UpdateTriggerState(rootPitch, rootVelocity, MIDI_CHANNEL, 1);
}

void ChordMemory_SetActive(unsigned char newChords)
{
  unsigned char previousChords;
  unsigned char heldCount;
  unsigned char heldIndex;
  unsigned char releaseMem;
  ChordHeldTrigger_t heldSnapshot[CHORD_HELD_TRIGGER_MAX];

  if (newChords == currentChords)
    return;

  previousChords = currentChords;
  heldCount = chordHeldTriggerCount;
  for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    heldSnapshot[heldIndex] = chordHeldTriggers[heldIndex];

  learningChord = false;

  if (heldCount > 0 && previousChords != CHORDS_MEM0 && newChords != CHORDS_MEM0
      && arpRoutingEnabled)
  {
    ARP_ClearPendingLatch();
    currentChords = newChords;
    for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    {
      releaseMem = ChordHeld_ResolveMem(heldSnapshot[heldIndex].mem, previousChords);
      Chord_ArpRemoveVoicing(heldSnapshot[heldIndex].pitch, releaseMem);
    }
    for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
      Chord_ArpAddVoicing(heldSnapshot[heldIndex].pitch, heldSnapshot[heldIndex].velocity, newChords);

    ARP_ChordPreserveHoldKeysDown(ARP_HoldKeysDownCountForChord());
    ARP_ChordReleaseFinished();
    for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
      ARP_UpdateTriggerState(heldSnapshot[heldIndex].pitch, heldSnapshot[heldIndex].velocity,
                             MIDI_CHANNEL, (chordSize[newChords - 1] > 0) ? 1 : 0);

    for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    {
      chordHeldTriggers[heldIndex] = heldSnapshot[heldIndex];
      chordHeldTriggers[heldIndex].mem = newChords;
    }
    chordHeldTriggerCount = heldCount;
    return;
  }

  if (heldCount > 0 && previousChords != CHORDS_MEM0)
  {
    for (heldIndex = 0; heldIndex < heldCount; ++heldIndex)
    {
      releaseMem = ChordHeld_ResolveMem(heldSnapshot[heldIndex].mem, previousChords);
      Chord_SendVoicing(heldSnapshot[heldIndex].pitch, heldSnapshot[heldIndex].velocity,
                        MIDI_CHANNEL, releaseMem, OFF);
    }
    if (!(arpRoutingEnabled && ARP_HoldMechanismActive()))
      chordHeldTriggerCount = 0;
  }

  currentChords = newChords;

  if (newChords != CHORDS_MEM0 && arpRoutingEnabled && ARP_HoldMechanismActive()
      && heldCount == 0 && ARP_StackNoteCount() > 0)
  {
    Chord_ApplySlotToLatchedArpStack(newChords);
    return;
  }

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
