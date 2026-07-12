/*
  // Arpegiator
  // created by Alpes Machines 2016
  // for Matrix Ctrlr embedded
  //
  //

*/

#include <avr/pgmspace.h>

#include "memo.h"
#include "ui_patch.h"
#include "ui_arp.h"
#include "seq.h"
#include "arp.h"
#include "din.h"
#include "device.h"
#include "swing.h"
#include "define.h"
#include "chaosmatrix.h"
#include "Midi.h"

////////////////////////////////////
// Globals
////////////////////////////////////
byte mClock; // clock tick
byte playArpTrigger[4];
unsigned int ui_aSpeed;
unsigned char ui_aMotif;
unsigned char ui_aMltp;
unsigned char ui_aGate;      // duration of each arpegiated note
unsigned char ui_aOctave;    // transpose value
bool ui_aHold; /* ARP hold (Shift+F1); ArpParameters[4]; F1 blinks when on with ACT */

bool active_arp;
bool arpRoutingEnabled; // ACT: route keybed into arpeggiator (F1); persisted in ArpParameters[16]
bool router_seq_tag;
/* N2D: echo BOTH arp and seq engine notes to the Core DIN out (for DAW/external gear). Runtime mirror
   of the global CORE_MIRROR_ARPSEQ_NOTES bit in coreMirrorFlags (EEPROM_CORE_MIRROR); NOT per-patch. */
bool arp_send_notes;
unsigned char pattern_number;

unsigned char arpNoteCount; // number of notes in aChord
byte aChord[ARP_MAX_NOTES][2];
const byte default_aChord[ARP_MAX_NOTES][2] PROGMEM = {
  {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
  {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}
};
byte aChordSorted[ARP_MAX_NOTES][2];
/* Must be >= ARP_MAX_NOTES * (ui_aOctave_max+1) * aMltp_MAX = 10*4*4 = 160.
   Old limit was 128, which was tight with ARP_MAX_NOTES=8 (8*4*4=128 exactly). */
#define ARP_CHORD_PLAY_SLOT_COUNT 160

byte aChordPlay[ARP_CHORD_PLAY_SLOT_COUNT][2]; // played chord
byte aChordLatch[ARP_MAX_NOTES][3]; /* notes to release when (un)latching */
unsigned char latchCounter; // counter for latch release

void ARP_ClearPendingLatch(void)
{
  latchCounter = 0;
}

static bool arpHoldWasActive;
static bool arpHoldAwaitingNewChord; /* all keys up while hold on → next chord replaces stack */
static unsigned char arpHoldKeysDownCount;
unsigned char aTik;
unsigned char aGate;
unsigned char aDiv; // time division of the arp
unsigned char aStep;
unsigned char aOctave;
unsigned char aMltp = 1;
unsigned char aStepMax;
unsigned char aPattern;
byte TrspA;
byte lastNote[4] = {0, 0, 0, 0};

unsigned char  ArpParameters[4][20]; // each device has its own ArpParameters[4][20]
unsigned char  ArpParametersOrig[20];

/* aChordPlay[128][2]: index = (arpNoteCount * octave * mltp) + (note * mltp + repeat-1); repeat starts at 1 */
static void arp_fill_chord_play_slot(unsigned char octaveIndex, unsigned char repeatIndex, unsigned char noteIndex)
{
  unsigned int chordPlayIndex =
      (unsigned int)(arpNoteCount * octaveIndex * aMltp) + (unsigned int)(noteIndex * aMltp + (repeatIndex - 1)); // k-1 because k starts at 1
  if (chordPlayIndex >= ARP_CHORD_PLAY_SLOT_COUNT)
    return;
  aChordPlay[chordPlayIndex][0] = aChordSorted[noteIndex][0] + 12 * octaveIndex;
  aChordPlay[chordPlayIndex][1] = aChordSorted[noteIndex][1];
}

void RouterSplit_MigrateArpOrigIfLegacyBankstick(unsigned char bankstick_marker_byte_127)
{
  if (bankstick_marker_byte_127 == ROUTER_SPLIT_BANKSTICK_LAYOUT_MARKER)
    return;
  /* Pre-0x2F layout: 0=A/S split, 1=S/A split, 2=ALL full keybed → remap to current enum. */
  switch (ArpParametersOrig[5])
  {
    case 0:
      ArpParametersOrig[5] = ROUTER_SPLIT_ARP_BELOW_SPLIT;
      break;
    case 1:
      ArpParametersOrig[5] = ROUTER_SPLIT_ARP_ABOVE_SPLIT;
      break;
    case 2:
      ArpParametersOrig[5] = ROUTER_SPLIT_FULL_KEYBED;
      break;
    default:
      break;
  }
}

const unsigned char Default_ArpParameters[20][3] PROGMEM = {
  // default, min, max
  {0, 0 , 6},   // patch midi clock
  {120, 20, 230},   // bpm value
  {0, 0, 1},  // [2] reserved (was arp_send_notes; N2D is now a global coreMirrorFlags bit, not per-patch)
  {0, 0, 1},  // grv
  {false, false, true}, // [4] ui_aHold — ARP hold (Shift+F1); F1 blinks when on with ACT
  {ROUTER_SPLIT_FULL_KEYBED, 0, 2},  // MOD: default AxS (full keybed); A/S=1; S/A=2
  {59, 1, 126}, // ui_aSplit = 59; // B before C3
  {3, 0, 6},  //  ui_TrspA = 3
  {3, 0, 6},  //  ui_TrspB = 3
  {3, 0, 10}, // SEQ preset encoder: 0 = patch snapshot; 1..10 = factory flash rows 0..9 (default 3 = Halloween row)
  {0, 0, 9},  //  typ (motif 0..9: Ordr Up Down Bnce UpDn Rand Conv BncD DnUp Divg)
  {5, 0, 13}, //  arp div index (index into arp_div[]; 0 = trg .. 13 = 1/1.)
  {1, 1,  4}, //  arp_mltp
  {3, 1, 95}, //  arpgate
  {0, 0, 3},  //  ui_aOctave 8va
  {0, 0, 1},  // [15] ui_seqLatch — SEQ latch (Shift+F2); F2 blinks when on with PLAY
  {false, false, true}, // [16] arpRoutingEnabled — ACT (F1 steady when on, hold off)
  {false, false, true}, // [17] ui_seqPlay — SEQ play armed (F2 steady when on, latch off)
  {3, 1, 47}, // seq speed max could be 96 (2mes)
  {0, 0, 32}, // seq Len stored in patch: 0 = no sequence, 1..32 = step count
};

/* Factory ARP demo presets (arpseq_presets, slots 0-7). One row per demo, columns:
   motif, div_index, mltp, gate, octave, trspA(unused), reserved, send(unused), setAB(unused), split(unused).
   BPM and transpose are NOT stored per preset (global tempo / performance-only transpose); split
   MODE/NOTE are shared Setup controls stored per-patch; N2D (send arp+seq notes to Core OUT) is a
   global coreMirrorFlags bit — so columns 5, 7, 8 and 9 are kept for layout but written as reserved 0
   by ArpSeqPreset_WriteFactoryDefaults.
   div is an index into arp_div[] (0..13); gate is ticks within the step (0 = legato, release at the
   division boundary), clamped to the step period arp_div[div]. div/gate were realigned when ARP timing
   was corrected to use arp_div[] ticks (was: raw index) so the row labels below are truthful; non-legato
   gates are ~50% of the division. Only regenerates on factory init / FORMAT_Memory(4).
   div labels: 0 trg 1 32T 2 1/32 3 16T 4 1/16 5 1/8T 6 1/8 7 1/4T 8 1/4 9 1/4. 10 1/2 11 1/2. 12 1/1 13 1/1.
   motif 0..9 (all selectable): 0 Ordr 1 Up 2 Down 3 Bnce 4 UpDn 5 Rand 6 Conv 7 BncD 8 DnUp 9 Divg. */
const unsigned char Default_ArpDemo[ARP_PRESET_DEMO_COUNT][10] PROGMEM = {
  //motif,div,mltp,gate,oct,trspA,rsv,send,MOD,split
  { 1,  6, 1,  6, 1, 0, 0, 1, ROUTER_SPLIT_FULL_KEYBED, 59 }, // 1 Up 1/8
  { 2,  6, 1,  0, 1, 0, 0, 1, ROUTER_SPLIT_FULL_KEYBED, 59 }, // 2 Down 1/8 legato
  { 4,  4, 1,  3, 2, 0, 0, 1, ROUTER_SPLIT_FULL_KEYBED, 59 }, // 3 UpDn 2oct 1/16
  { 0,  6, 2,  6, 0, 0, 0, 1, ROUTER_SPLIT_FULL_KEYBED, 59 }, // 4 Ordr ratchet 1/8
  { 5,  6, 1,  6, 2, 0, 0, 1, ROUTER_SPLIT_FULL_KEYBED, 59 }, // 5 Rand 2oct 1/8
  { 3,  6, 1,  0, 1, 0, 0, 1, ROUTER_SPLIT_FULL_KEYBED, 59 }, // 6 Bnce legato 1/8
  { 8,  4, 1,  3, 1, 0, 0, 1, ROUTER_SPLIT_FULL_KEYBED, 59 }, // 7 DnUp fast 1/16
  { 1,  8, 3, 12, 3, 0, 0, 1, ROUTER_SPLIT_FULL_KEYBED, 59 }, // 8 Up big x3 1/4
};

//////////////////////////////////////////////////////////////////////////////////////
// fill ui_* with ArpParameters[device]
//////////////////////////////////////////////////////////////////////////////////////
void ArpParameters_Load(unsigned char device)
{
  if (device > MATRIX_DEVICE_D)
    return;

#if DEBUG_eeprom
  Serial.print(F("ArpParameters_Load(")); Serial.print(device + 0x0a, HEX); Serial.println(F(")"));
#endif

  /* Clamp Orig[] when bankstick holds out-of-range values (first load or legacy patch). */
  for (unsigned char k = 0; k < 20; ++k)
  {
    if ((ArpParametersOrig[k] < (pgm_read_byte_near (&Default_ArpParameters[k][1]))) || (ArpParametersOrig[k] > (pgm_read_byte_near (&Default_ArpParameters[k][2]))))
      ArpParametersOrig[k] = pgm_read_byte_near (&Default_ArpParameters[k][0]);
  }

  for (unsigned char k = 0; k < 20; ++k)
    ArpParameters[device][k] = ArpParametersOrig[k];

  ARP_ResetChordStack();

  bpm = ArpParameters[device][1]; uClock.setTempo(bpm);
  /* [2] reserved: N2D (arp+seq notes to Core OUT) is a global coreMirrorFlags bit, not per-patch. */
  /* [3] reserved (legacy groove; swing is global ui_swing on SWG page). */
  ui_aHold = ArpParameters[device][4];
  ui_SetAB = ArpParameters[device][5];
  ui_aSplit = ArpParameters[device][6];
  ui_TrspA = ArpParameters[device][7];
  ui_TrspB = ArpParameters[device][8];
  seqNbr = ArpParameters[device][9];
  ui_aMotif = ArpParameters[device][10];
  arp_div_index = ArpParameters[device][11];
  ui_aMltp = ArpParameters[device][12];
  ui_aGate = ArpParameters[device][13];
  ui_aOctave = ArpParameters[device][14];
  ui_seqLatch = ArpParameters[device][15];
  arpRoutingEnabled = ArpParameters[device][16];
  ui_seqPlay = ArpParameters[device][17];
  seqSpeed = ArpParameters[device][18];
  seqLength = ArpParameters[device][19];

  UI_Arp_EnforceMutualExclusiveArpSeqInFullKeybed();
  ARP_InitHoldStackState();
}

//////////////////////////////////////////////////////////////////////////////////////
// store ui_* into ArpParameters[device]
//////////////////////////////////////////////////////////////////////////////////////
void ArpParameters_Store(unsigned char device)
{
  if (device > MATRIX_DEVICE_D)
    return;

#if DEBUG_eeprom
  Serial.print(F("ArpParameters_Store(")); Serial.print(device + 0x0a, HEX); Serial.println(F(")"));
#endif

  ArpParametersOrig[0 ] = ArpParameters[device][0] = systmClock ;// Clock source
    ArpParametersOrig[1 ] = ArpParameters[device][1] = bpm ;
    ArpParametersOrig[2 ] = ArpParameters[device][2] = 0; // reserved (N2D now global in coreMirrorFlags)
    ArpParametersOrig[3 ] = ArpParameters[device][3] = 0; // reserved (swing is global ui_swing)
    ArpParametersOrig[4 ] = ArpParameters[device][4] = ui_aHold ;
    ArpParametersOrig[5 ] = ArpParameters[device][5] = ui_SetAB ;
    ArpParametersOrig[6 ] = ArpParameters[device][6] = ui_aSplit ;
    ArpParametersOrig[7 ] = ArpParameters[device][7] = ui_TrspA ;
    ArpParametersOrig[8 ] = ArpParameters[device][8] = ui_TrspB ;
    ArpParametersOrig[9 ] = ArpParameters[device][9] = seqNbr ;
    ArpParametersOrig[10 ] = ArpParameters[device][10] = ui_aMotif ;
    ArpParametersOrig[11 ] = ArpParameters[device][11] = arp_div_index ;
    ArpParametersOrig[12 ] = ArpParameters[device][12] = ui_aMltp ;
    ArpParametersOrig[13 ] = ArpParameters[device][13] = ui_aGate ;
    ArpParametersOrig[14 ] = ArpParameters[device][14] = ui_aOctave ;
    ArpParametersOrig[15 ] = ArpParameters[device][15] = ui_seqLatch;
    ArpParametersOrig[16 ] = ArpParameters[device][16] = arpRoutingEnabled ;
    ArpParametersOrig[17 ] = ArpParameters[device][17] = ui_seqPlay ;
    ArpParametersOrig[18 ] = ArpParameters[device][18] = seqSpeed ;
  ArpParametersOrig[19 ] = ArpParameters[device][19] = seqLength ;

  /* Bankstick write: PATCH_Store / Write_Patch_To_BS. */
}

//////////////////////////////////////////////////////////////////////////////////////
// Init the ui_*, ArpParameters[device] & ArpParametersOrig with Default_ArpParameters
//////////////////////////////////////////////////////////////////////////////////////
void ArpParameters_Init(unsigned char device)
{
  if (device > MATRIX_DEVICE_D)
    return;

#if DEBUG_eeprom
  Serial.print(F("ArpParameters_Init(")); Serial.print(device + 0x0a, HEX); Serial.println(F(")"));
#endif

  for (unsigned char k = 0; k < 20; ++k)
    ArpParameters[device][k] = ArpParametersOrig[k] = pgm_read_byte_near(&Default_ArpParameters[k][0]);

  bpm = ArpParameters[device][1]; uClock.setTempo(bpm);
  /* [2] reserved: N2D is global (coreMirrorFlags), not reset by patch init. */
  /* [3] reserved (legacy groove; swing is global ui_swing on SWG page). */
  ui_aHold = ArpParameters[device][4];
  ui_SetAB = ArpParameters[device][5];
  ui_aSplit = ArpParameters[device][6];
  ui_TrspA = ArpParameters[device][7];
  ui_TrspB = ArpParameters[device][8];
  seqNbr = ArpParameters[device][9];
  ui_aMotif = ArpParameters[device][10];
  arp_div_index = ArpParameters[device][11];
  ui_aMltp = ArpParameters[device][12];
  ui_aGate = ArpParameters[device][13];
  ui_aOctave = ArpParameters[device][14];
  ui_seqLatch = ArpParameters[device][15];
  arpRoutingEnabled = ArpParameters[device][16];
  ui_seqPlay = ArpParameters[device][17];
  seqSpeed = ArpParameters[device][18];
  seqLength = ArpParameters[device][19];
}

//////////////////////////////////////////////////////////////////////////////////////
// reset and clean the arp parameters with default & null values
//////////////////////////////////////////////////////////////////////////////////////
void ARP_GLOBAL_INIT(unsigned char device)
{
#if DEBUG_eeprom
  Serial.print(F("ARP_GLOBAL_INIT(")); Serial.print(device + 0x0a, HEX); Serial.println(F(")"));
#endif

  if (device > MATRIX_DEVICE_D)
    return;

  ARP_PlayFromClockTick(); // does empty the stack

  ARP_ResetChordStack();

  arpNoteCount = aStepMax = aStep = 0;
  ArpParameters_Init(device); // set default arp parameters

  Init_Seq();

}

/////////////////////////////////////////////////////////////////////////////////////
// fill the arpegio chord with null
/////////////////////////////////////////////////////////////////////////////////////
void ARP_ResetChordStack(void)
{
  for (byte i = 0; i < ARP_MAX_NOTES; i++)
  {
    for (byte j = 0; j < 2; j++)
    {
      aChord[i][j] = 0;
    }
  }
  arpNoteCount = 0;
  latchCounter = 0;
  arpHoldWasActive = false;
  arpHoldAwaitingNewChord = false;
  arpHoldKeysDownCount = 0;

#if DEBUG_ARP
  Serial.println(F("ARP_ResetChordStack()"));
#endif
}

void ARP_KillLastPlayedNote(void)
{
  if (!lastNote[3])
    return;

  MatrixDevice_SendNoteOff(device, lastNote[0], lastNote[1], lastNote[2]);
  if (arp_send_notes)
    MIDI3.sendNoteOff(lastNote[0], lastNote[1], lastNote[2]);
  lastNote[3] = false;
}

void ARP_DisarmPlayback(void)
{
  ARP_KillLastPlayedNote();
  ARP_ResetChordStack();
  active_arp = false;
  aStep = 0;
  aTik = 0;
  ARP_InitHoldStackState();
}

static void ARP_ClearStackForHoldReplace(void)
{
  ARP_KillLastPlayedNote();
  ARP_ClearPendingLatch();
  arpNoteCount = 0;
  aStep = 0;
  aTik = 0;
  active_arp = false;
  for (unsigned char i = 0; i < ARP_MAX_NOTES; ++i)
  {
    aChord[i][0] = 0;
    aChord[i][1] = 0;
  }
}

void ARP_ClearNoteStackForHoldReplace(void)
{
  ARP_ClearStackForHoldReplace();
}

unsigned char ARP_StackNoteCount(void)
{
  return arpNoteCount;
}

unsigned char ARP_LatchedStackTriggerRoot(unsigned char *rootPitch, unsigned char *rootVelocity)
{
  unsigned char noteIndex;
  unsigned char lowestPitch = 127;
  unsigned char lowestVelocity = 0;
  bool foundLowest = false;

  if (rootPitch == 0 || rootVelocity == 0)
    return 0;

  if (playArpTrigger[2] == MIDI_CHANNEL && playArpTrigger[3])
  {
    *rootPitch = playArpTrigger[0];
    *rootVelocity = playArpTrigger[1];
    return 1;
  }

  for (noteIndex = 0; noteIndex < arpNoteCount; ++noteIndex)
  {
    if (aChord[noteIndex][0] < lowestPitch)
    {
      lowestPitch = aChord[noteIndex][0];
      lowestVelocity = aChord[noteIndex][1];
      foundLowest = true;
    }
  }

  if (!foundLowest)
    return 0;

  *rootPitch = lowestPitch;
  *rootVelocity = lowestVelocity;
  return 1;
}

static unsigned char ARP_HoldKeysDownCountForEngage(void)
{
  return ChordMemory_HoldEngageKeyCount(arpNoteCount);
}

static void ARP_OnHoldEngaged(void)
{
  ARP_ClearPendingLatch();
  arpHoldAwaitingNewChord = (arpNoteCount == 0);
  arpHoldKeysDownCount = ARP_HoldKeysDownCountForEngage();
}

static void ARP_OnHoldDisengaged(void)
{
  ARP_ReleaseLatchedNoteOffs(true);
  arpHoldKeysDownCount = 0;
  arpHoldAwaitingNewChord = false;
}

void ARP_InitHoldStackState(void)
{
  arpHoldWasActive = (ARP_HoldMechanismActive() != 0);
  arpHoldAwaitingNewChord = (arpNoteCount == 0);
  arpHoldKeysDownCount = arpHoldWasActive ? ARP_HoldKeysDownCountForEngage() : 0;
  ARP_ClearPendingLatch();
}

void ARP_SyncHoldStackEngage(void)
{
  unsigned char holdActive = ARP_HoldMechanismActive();
  if (holdActive && !arpHoldWasActive)
    ARP_OnHoldEngaged();
  else if (!holdActive && arpHoldWasActive)
    ARP_OnHoldDisengaged();
  arpHoldWasActive = (holdActive != 0);
}

//////////////////////////////////////////////////////////////////////////////////////
/// This function activate the arpegiator
//////////////////////////////////////////////////////////////////////////////////////
void Active_Arp(unsigned char state)
{
  switch (state)
  {
    case true: // = 1
      send_stop = false;
      send_start = true; // = MCLOCKDoplay
      arpRoutingEnabled = true;
      active_arp = true;
      break;

    case false: // = 0
      send_start = false;
      send_stop = true;
      arpRoutingEnabled = false;
      active_arp = false;
      break;

    default:
      break;
  }
#if DEBUG_ARP
  Serial.print(F("Active_Arp() =  "));
  Serial.println(active_arp, DEC);
#endif
}

/////////////////////////////////////////////////////////////////////////////////////
// update aChord array (from router.ino)
/////////////////////////////////////////////////////////////////////////////////////
static void ARP_RemovePitchFromStack(unsigned char pitch)
{
  for (unsigned char noteIndex = 0; noteIndex < arpNoteCount; ++noteIndex)
  {
    if (aChord[noteIndex][0] != pitch)
      continue;

    for (unsigned char shiftIndex = noteIndex; (shiftIndex + 1) < arpNoteCount; ++shiftIndex)
    {
      aChord[shiftIndex][0] = aChord[shiftIndex + 1][0];
      aChord[shiftIndex][1] = aChord[shiftIndex + 1][1];
    }
    --arpNoteCount;
    if (arpNoteCount == 255)
      arpNoteCount = 0;
    return;
  }
}

/* Chord interval release without hold: remove from stack immediately. */
void ARP_ChordReleasePitch(unsigned char pitch)
{
  if (!arpRoutingEnabled)
    return;

  ARP_RemovePitchFromStack(pitch);
}

static bool ARP_AppendPitchToStack(unsigned char pitch, unsigned char velocity)
{
  for (unsigned char noteIndex = 0; noteIndex < arpNoteCount; ++noteIndex)
  {
    if (pitch == aChord[noteIndex][0])
    {
      aChord[noteIndex][1] = velocity;
      return false;
    }
  }

  if (arpNoteCount < ARP_MAX_NOTES)
  {
    aChord[arpNoteCount][0] = pitch;
    aChord[arpNoteCount][1] = velocity;
    ++arpNoteCount;
  }
  else
  {
    for (unsigned char shiftIndex = 0; shiftIndex + 1 < ARP_MAX_NOTES; ++shiftIndex)
    {
      aChord[shiftIndex][0] = aChord[shiftIndex + 1][0];
      aChord[shiftIndex][1] = aChord[shiftIndex + 1][1];
    }
    aChord[ARP_MAX_NOTES - 1][0] = pitch;
    aChord[ARP_MAX_NOTES - 1][1] = velocity;
  }
  return true;
}

/* Slot re-voice: add interval without hold-replace or key-down counting. */
void ARP_ChordStackAddPitch(unsigned char pitch, unsigned char velocity)
{
  if (!arpRoutingEnabled)
    return;

  ARP_AppendPitchToStack(pitch, velocity);
  if (arpNoteCount > 0)
    active_arp = true;
}

void ARP_ChordPreserveHoldKeysDown(unsigned char keysDownCount)
{
  if (!ARP_HoldMechanismActive())
    return;

  arpHoldKeysDownCount = keysDownCount;
  arpHoldAwaitingNewChord = (keysDownCount == 0);
}

void ARP_ChordReleaseFinished(void)
{
  if (arpNoteCount != 0)
    return;

  active_arp = false;
  aTik = 0;
  aStep = 0;
  ARP_KillLastPlayedNote();
}

void ARP_ChordHoldAfterTriggerReleased(void)
{
  if (!ARP_HoldMechanismActive())
    return;

  if (arpHoldKeysDownCount > 0)
    --arpHoldKeysDownCount;
  if (arpHoldKeysDownCount == 0)
    arpHoldAwaitingNewChord = true;
}

/* Chord trigger = one physical key; undo per-interval hold increments from ARP_UpdateNoteStack. */
void ARP_ChordHoldAfterTriggerOn(unsigned char holdKeysDownBefore)
{
  if (!ARP_HoldMechanismActive())
    return;

  if (arpHoldKeysDownCount > holdKeysDownBefore)
    arpHoldKeysDownCount = holdKeysDownBefore + 1;
}

unsigned char ARP_HoldKeysDownCountForChord(void)
{
  return arpHoldKeysDownCount;
}

unsigned char ARP_HoldAwaitingNewChord(void)
{
  return (unsigned char)arpHoldAwaitingNewChord;
}

void ARP_UpdateNoteStack(unsigned char pitch, unsigned char velocity, unsigned char channel, unsigned char type)
{
  // updating the notestack
  switch (type)
  {
    case 0: // noteOff
      // if hold (arp) is active and keys released, don't forward event to aChord
      if (ARP_HoldMechanismActive())
      {
        ARP_CaptureLatchNoteOff(pitch, velocity, channel);
        if (arpHoldKeysDownCount > 0)
          --arpHoldKeysDownCount;
        if (arpHoldKeysDownCount == 0)
          arpHoldAwaitingNewChord = true;
        return;
      }

      ARP_RemovePitchFromStack(pitch);
      break;

    case 1: // noteOn
      if (ARP_HoldMechanismActive())
      {
        if (arpHoldAwaitingNewChord)
        {
          ARP_ClearStackForHoldReplace(); // arpNoteCount → 0, so duplicate scan below has no iterations
          arpHoldAwaitingNewChord = false;
          arpHoldKeysDownCount = 0;
        }
      }
      if (ARP_AppendPitchToStack(pitch, velocity) && ARP_HoldMechanismActive()
          && arpHoldKeysDownCount < 255)
        ++arpHoldKeysDownCount;
      break;

    case 3: // HOLD Notes released (act like notesOff events)
      ARP_RemovePitchFromStack(pitch);
      break;

    default:
      break;
  }
#if DEBUG_ARPN
  Serial.println(F("ARP_UpdateNoteStack()"));
  Serial.print(F("arpNoteCount = ")); Serial.println(arpNoteCount, DEC); Serial.println();
#endif
}

//////////////////////////////////////////////////////////////////////////////////////////
//
///////////////////////////////////////////////////////////////////////////////////////////////
void ARP_UpdateTriggerState(byte pitch, byte velocity, byte channel, bool type)
//{
//  if (arpRoutingEnabled && channel == MIDI_CHANNEL && (arpNoteCount < 7))
//  {
//    switch (type)
//    {
//      case 0 : // NoteOff
//        if (arpNoteCount == 0) // commented in 0.99h
//        {
//          active_arp = false;
//          aTik = 0; // ajout 099h
//        }
//#if DEBUG_ARPN
//        Serial.print(F("PlayArp()::NoteOff, arpNoteCount = ")); Serial.println(arpNoteCount, DEC); Serial.println();
//#endif
//        break;
//
//      case 1 : // NoteOn
//        // we can't record :
//        //   ui_seqRec = false;
//        active_arp = true;
//        if (arpNoteCount == 1)
//        {
//          aTik = 0; // reset arp tick at first note received
//          weakTap = false;
//        }
//#if DEBUG_ARPN
//        Serial.print(F("PlayArp()::Note On arpNoteCount = ")); Serial.println(arpNoteCount, DEC); Serial.println();
//#endif
//
//        playArpTrigger[0] = pitch;
//        playArpTrigger[1] = velocity;
//        playArpTrigger[2] = channel;
//        playArpTrigger[3] = type; // = seqTrig (on/off = true/false)
//        break;
//
//      default :
//        break;
//    }
//  }
//  else
//    return;
//}

{
  if (!(arpRoutingEnabled && channel == MIDI_CHANNEL))
    return;

  /* Note Off must still run when stack is full so arp state clears; Note On cap is in ARP_UpdateNoteStack. */
  if (type) {
    // we can't record :
    //   ui_seqRec = false;
    active_arp = true;
    if (arpNoteCount == 1)
    {
      aTik = 0; // reset arp tick at first note received
      Swing_ResetEnginePhase(SWING_ENGINE_ARP);
    }
#if DEBUG_ARPN
    Serial.print(F("PlayArp()::Note On arpNoteCount = ")); Serial.println(arpNoteCount, DEC); Serial.println();
#endif

    playArpTrigger[0] = pitch;
    playArpTrigger[1] = velocity;
    playArpTrigger[2] = channel;
    playArpTrigger[3] = type; // NoteOn=true / NoteOff=false (same sense as seqTrig in SEQ)
  }
  else {
    if (arpNoteCount == 0)
    {
      active_arp = false;
      aTik = 0; // reset tick when chord stack is empty (added 0.99h)
    }
#if DEBUG_ARPN
    Serial.print(F("PlayArp()::NoteOff, arpNoteCount = ")); Serial.println(arpNoteCount, DEC); Serial.println();
#endif
  }
}
/////////////////////////////////////////////////////////////////////////////////////
// order (or not) the aChord stack
/////////////////////////////////////////////////////////////////////////////////////
void ARP_BuildPlayableChord(unsigned char typ, unsigned char stepmax, unsigned char transpose)
{
  if (typ) // sort pitches from low to high
  {
    // 1st, copy the stack
    for (unsigned char i = 0; i < arpNoteCount; i++)
    {
      aChordSorted[i][0] = aChord[i][0] + ((transpose << 2) + (transpose << 3) - 36); // pitch
      aChordSorted[i][1] = aChord[i][1];  // velocity
    }
    // then, order the stack
    for (unsigned char i = 0; i < arpNoteCount; i++)
    {
      for (unsigned char j = i + 1; j < arpNoteCount; j++)
      {
        if (aChordSorted[i][0] > aChordSorted[j][0]) // from lowest to highest
        {
          // http://www.vipan.com/htdocs/bitwisehelp.html (faster, no swaptmp)
          aChordSorted[i][0] ^= aChordSorted[j][0];
          aChordSorted[i][1] ^= aChordSorted[j][1];

          aChordSorted[j][0] ^= aChordSorted[i][0];
          aChordSorted[j][1] ^= aChordSorted[i][1];

          aChordSorted[i][0] ^= aChordSorted[j][0];
          aChordSorted[i][1] ^= aChordSorted[j][1];
        }
      }
    }
  }
  else // don't change (PlayOrder)
  {
    for (unsigned char i = 0; i < arpNoteCount; i++)
    {
      aChordSorted[i][0] = aChord[i][0] + ((transpose << 2) + (transpose << 3) - 36); // pitch
      aChordSorted[i][1] = aChord[i][1];  // velocity
    }
  }
}

/////////////////////////////////////////////////////////////////////////////////////
// Arpegiate function (notes to play)
/////////////////////////////////////////////////////////////////////////////////////
void ARP_PlayFromClockTick(void)
{
  if (active_arp == true)// && (arpNoteCount) && (aChord[aStep][0] != 255)) // single condition only, otherwise problem when aStep == 0
  {
    /* Step boundary: recompute aDiv from arp_div[] (swing preserves pair length 2*baseDiv). */
    if (aTik == 0)
    {
      unsigned char baseDiv = (unsigned char)arp_div[(arp_div_index <= 13) ? arp_div_index : 0];
      aDiv = (ui_swing > 0)
             ? Swing_AdjustStepPeriod(baseDiv, SWING_ENGINE_ARP)
             : baseDiv;
      aGate = ui_aGate;
      aOctave = ui_aOctave;
      aMltp = ui_aMltp;
      aPattern = ui_aMotif;
      TrspA = ui_TrspA;
      aStepMax = arpNoteCount * (aOctave + 1) * aMltp; // define max aStep
      if (aStepMax > ARP_CHORD_PLAY_SLOT_COUNT)
        aStepMax = ARP_CHORD_PLAY_SLOT_COUNT;
      if (aStepMax == 255) aStepMax = 0; // unsigned char overflow guard

#if DEBUG_ARPN
      Serial.println(F("ARP_PlayFromClockTick()"));
      Serial.print("aStepMax = "); Serial.println(aStepMax);
#endif

      // sort aChord
      ARP_BuildPlayableChord(aPattern, aStepMax, TrspA);
      // set the step
      /* aChordPlay from aChordSorted; pattern modulation not implemented */
      for (unsigned char j = 0; j <= aOctave; ++j) {
        for (unsigned char k = 1; k <= aMltp ; ++k) { // nbr of repeat
          for (unsigned char i = 0; i < arpNoteCount; ++i)
            arp_fill_chord_play_slot(j, k, i);
        }
      }
#if DEBUG_ARP2CHORD
      Serial.println(F("ARP_PlayFromClockTick()"));
      Serial.println("aChordPlay :");
      for (unsigned char j = 0; j <= aOctave; ++j) {
        for (unsigned char k = 1; k <= aMltp ; ++k) { // nbr of repeat
          for (unsigned char i = 0; i < arpNoteCount; ++i) {
            Serial.print(aChordPlay[(arpNoteCount * j * aMltp) + (i * aMltp + (k - 1))][0], HEX); Serial.print(", "); Serial.println(aChordPlay[(arpNoteCount * j * aMltp) + (i * aMltp + (k - 1))][0][1], HEX);
          }
        }
      }
#endif

      // send Note On event:
      MatrixDevice_SendNoteOn(device, aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      if (arp_send_notes)
      {
        MIDI3.sendNoteOn(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      }

      // notice last note to kill at the very end:
      lastNote[0] = aChordPlay[aStep][0];
      lastNote[1] = aChordPlay[aStep][1];
      lastNote[2] = MIDI_CHANNEL;
      lastNote[3] = true; // remind you to kill last note if necessary

#if DEBUG_ARP2
      Serial.println(F("ARP_PlayFromClockTick()"));
      Serial.print(F("Note On : ")); Serial.print(aChord[aStep][0], DEC); Serial.print(F(" ")); Serial.print(aChord[aStep][1], DEC); Serial.print(F(" ch: ")); Serial.println(MIDI_CHANNEL, DEC);
#endif
    }

    /* Gate end follows swung step when swing shortens a beat below ui_aGate (matches SEQ). */
    unsigned char gateEndTick = aGate;
    if (ui_swing > 0 && aDiv > 0U && aDiv < gateEndTick)
      gateEndTick = aDiv;

    if (aGate > 0 && aTik == gateEndTick)
    {
      //if(AB_ArpSeq_Cfg)
      MatrixDevice_SendNoteOff(device, aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      if (arp_send_notes)
      {
        MIDI3.sendNoteOff(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      }
      lastNote[0] = aChordPlay[aStep][0];
      lastNote[1] = aChordPlay[aStep][1];
      lastNote[2] = MIDI_CHANNEL;
      lastNote[3] = false; // no need to kill the note as it has just been done

#if DEBUG_ARP2
      Serial.println(F("ARP_PlayFromClockTick()"));
      Serial.print(F("Note Off : ")); Serial.print(aChordPlay[aStep][0], DEC); Serial.print(F(" ")); Serial.print(aChordPlay[aStep][1], DEC); Serial.print(F(" ch: ")); Serial.println(MIDI_CHANNEL, DEC);
#endif

#if DEBUG_ARP2STEP
      Serial.println(F("ARP_PlayFromClockTick()"));
      Serial.print(F("aStep = ")); Serial.println(aStep, DEC);
#endif

    }

    ///////////////////////////////////////////
    // time to pass to next note of Chord and define next step (end of loop)
    //    if (aTik == (aGate + aGate))
    if (aTik == aDiv) // at least = 1
    {
      /* Legato gate (ui_aGate==0): release at subdivision boundary so NoteOff never coincides with NoteOn on tik 0. */
      if (aGate == 0)
      {
        MatrixDevice_SendNoteOff(device, aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
        if (arp_send_notes)
        {
          MIDI3.sendNoteOff(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
        }
        lastNote[0] = aChordPlay[aStep][0];
        lastNote[1] = aChordPlay[aStep][1];
        lastNote[2] = MIDI_CHANNEL;
        lastNote[3] = false;
      }

      Swing_NotifyStepAdvanced(SWING_ENGINE_ARP);
      aTik = 0; // reset

#if DEBUG_ARPN
      Serial.print(F("aTik==aDiv./ arpNoteCount = ")); Serial.println(arpNoteCount, DEC);
#endif

      ARP_AdvanceStepByPattern(aPattern, aStepMax);

#if DEBUG_ARP2STEP
      Serial.print(F("reset aStep = ")); Serial.println(aStep, DEC);
#endif

      return;
    }

    ///////////////////////////////////////////
    // increment tiks, and loop if necessary DON'T CHANGE THIS STEP PLACEMENT 0.99h or mute note
    ++aTik;

    if (arpNoteCount == 0)
    {
      aStep = 0;
      aTik = 0;
      active_arp = false; // commmentr 0.99l
    }
  }
  else
  {
    // nope
    if (arpNoteCount == 0)
    {
      aStep = 0;
      aTik = 0;
      active_arp = false; // commmentr  0.99l
    }

#if DEBUG_ARP2
    //  Serial.print(F("else of ARP_PlayFromClockTick() : ")); Serial.println();
#endif
  }


  ///////////////////////////////////////////
  // kill last note, reset aStep, aTik
  if ((lastNote[3] == true) && (arpNoteCount == 0)) // prior 0.99l
    //  if ((lastNote[3] == true) && (active_arp = false)) // since 0.99l2 BUGGY
  {
    MatrixDevice_SendNoteOff(device, lastNote[0], lastNote[1], lastNote[2]);
    if (arp_send_notes)
    {
      MIDI3.sendNoteOff(lastNote[0], lastNote[1], lastNote[2]);
    }
    //active_arp = false;
    aTik = aStep = 0;
    ARP_ResetChordStack();
    lastNote[3] = false;

#if DEBUG_ARP2
    Serial.print(F("kill last note")); Serial.println();
#endif
  }
}

/////////////////////////////////////////////////////////////////////////////////////
// Arpegiate function (notes to play) with CV Trigger
/////////////////////////////////////////////////////////////////////////////////////
void ARP_PlayFromGateEdge(bool gateHigh)
{
  if (active_arp == true)// && (arpNoteCount) && (aChord[aStep][0] != 255)) // single condition only, otherwise problem when aStep == 0
  {
    ///////////////////////////////////////////
    // trigger : 1st pass is not weak, 2nd pass is weak, and so on...
    if (gateHigh == true)
    {
      // update parameters :
      aDiv = arp_div_index = 0;
      aOctave = ui_aOctave;
      aMltp = ui_aMltp;
      aPattern = ui_aMotif;
      TrspA = ui_TrspA;
      aStepMax = arpNoteCount * (aOctave + 1) * aMltp;
      if (aStepMax > ARP_CHORD_PLAY_SLOT_COUNT)
        aStepMax = ARP_CHORD_PLAY_SLOT_COUNT;
      if (aStepMax == 255) aStepMax = 0; // unsigned char overflow guard

#if DEBUG_ARPN
      Serial.println(F("ARP_PlayFromGateEdge()"));
      Serial.print("aStepMax = "); Serial.println(aStepMax);
#endif

      // sort aChord
      ARP_BuildPlayableChord(aPattern, aStepMax, TrspA);

      /* aChordPlay from aChordSorted; pattern modulation not implemented */
      for (unsigned char j = 0; j <= aOctave; ++j) {
        for (unsigned char k = 1; k <= aMltp ; ++k) { // nbr of repeat
          for (unsigned char i = 0; i < arpNoteCount; ++i)
            arp_fill_chord_play_slot(j, k, i);
        }
      }
#if DEBUG_ARP2CHORD
      Serial.println("aChordPlay :");
      for (unsigned char j = 0; j <= aOctave; ++j) {
        for (unsigned char k = 1; k <= aMltp ; ++k) { // nbr of repeat
          for (unsigned char i = 0; i < arpNoteCount; ++i) {
            Serial.print(aChordPlay[(arpNoteCount * j * aMltp) + (i * aMltp + (k - 1))][0], HEX); Serial.print(", "); Serial.println(aChordPlay[(arpNoteCount * j * aMltp) + (i * aMltp + (k - 1))][0][1], HEX);
          }
        }
      }
#endif

      // send Note On event:
      MatrixDevice_SendNoteOn(device, aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      if (arp_send_notes)
      {
        MIDI3.sendNoteOn(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      }

      // notice last note to kill at the very end:
      lastNote[0] = aChordPlay[aStep][0];
      lastNote[1] = aChordPlay[aStep][1];
      lastNote[2] = MIDI_CHANNEL;
      lastNote[3] = true; // remind you to kill last note if necessary

#if DEBUG_ARP2
      Serial.print(F("Note On : ")); Serial.print(aChord[aStep][0], DEC); Serial.print(F(" ")); Serial.print(aChord[aStep][1], DEC); Serial.print(F(" ch: ")); Serial.println(MIDI_CHANNEL, DEC);
#endif
    }



    ///////////////////////////////////////////
    // gate is ending
    if (gateHigh == false)
    {
      //if(AB_ArpSeq_Cfg)
      MatrixDevice_SendNoteOff(device, aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      if (arp_send_notes)
      {
        MIDI3.sendNoteOff(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      }
      lastNote[0] = aChordPlay[aStep][0];
      lastNote[1] = aChordPlay[aStep][1];
      lastNote[2] = MIDI_CHANNEL;
      lastNote[3] = false; // no need to kill the note as it has just been done

#if DEBUG_ARP2
      Serial.print(F("Note Off : ")); Serial.print(aChordPlay[aStep][0], DEC); Serial.print(F(" ")); Serial.print(aChordPlay[aStep][1], DEC); Serial.print(F(" ch: ")); Serial.println(MIDI_CHANNEL, DEC);
#endif

#if DEBUG_ARP2STEP
      Serial.print(F("aStep = ")); Serial.println(aStep, DEC);
#endif

      ///////////////////////////////////////////
      // time to pass to next note of Chord and define next step (end of loop)

      ARP_AdvanceStepByPattern(aPattern, aStepMax);

#if DEBUG_ARP2STEP
      Serial.print(F("reset aStep = ")); Serial.println(aStep, DEC);
#endif

      return;
    }

    ///////////////////////////////////////////
    // increment tiks, and loop if necessary DON'T CHANGE THIS STEP PLACEMENT 0.99h or mute note
    //++aTik;

    if (arpNoteCount == 0)
    {
      aStep = 0;
      //aTik = 0;
      active_arp = false; // commmentr 0.99l
    }
  }
  else
  {
    // nope
    if (arpNoteCount == 0)
    {
      aStep = 0;
      //aTik = 0;
      gateHigh = true;
      active_arp = false; // commmentr  0.99l
    }

#if DEBUG_ARP2
    //  Serial.print(F("else of ARP_PlayFromClockTick() : ")); Serial.println();
#endif
  }


  ///////////////////////////////////////////
  // kill last note, reset aStep, aTik
  if ((lastNote[3] == true) && (arpNoteCount == 0)) // prior 0.99l
    //  if ((lastNote[3] == true) && (active_arp = false)) // since 0.99l2 BUGGY
  {
    MatrixDevice_SendNoteOff(device, lastNote[0], lastNote[1], lastNote[2]);
    if (arp_send_notes)
    {
      MIDI3.sendNoteOff(lastNote[0], lastNote[1], lastNote[2]);
    }
    //active_arp = false;
    aTik = aStep = 0;
    ARP_ResetChordStack();
    lastNote[3] = false;


#if DEBUG_ARP2
    Serial.print(F("kill last note")); Serial.println();
#endif
  }
}

/////////////////////////////////////////////////////////////////////////////////////
// Hold captured Notes off
/////////////////////////////////////////////////////////////////////////////////////
void ARP_CaptureLatchNoteOff(byte pitch, byte velocity, byte channel)
{
  if (latchCounter >= ARP_MAX_NOTES)
    return;

  aChordLatch[latchCounter][0] = pitch;
  aChordLatch[latchCounter][1] = velocity;
  aChordLatch[latchCounter][2] = channel;

  ++latchCounter;
}


/////////////////////////////////////////////////////////////////////////////////////
// release captured Notes off
/////////////////////////////////////////////////////////////////////////////////////
void ARP_ReleaseLatchedNoteOffs(bool releaseNow)
{
  //unsigned char latchCounter = sizeof(aChordLatch) / sizeof(aChordLatch[0]); // crashes Arduino!
  unsigned char i = 0; // our counter

  if (releaseNow) // if true, release the array then reset the counter
  {
    if (arpRoutingEnabled)
    {
      while (i < latchCounter)
      {
        ARP_UpdateNoteStack( aChordLatch[i][0], aChordLatch[i][1], aChordLatch[i][2], 3);
        ARP_UpdateTriggerState( aChordLatch[i][0],  aChordLatch[i][1],  aChordLatch[i][2], 0);
        ++i;
      }
      latchCounter = 0; // reset
    }
    else
    {
      while (i < latchCounter)
      {
        MatrixDevice_SendNoteOff(device,  aChordLatch[i][0], aChordLatch[i][1], aChordLatch[i][2] );
        ++i;
      }
      latchCounter = 0; // reset
    }
  }
  else
    return;

}

/////////////////////////////////////////////////////////////////////////////////////
// the different arpegio motifs
// https://github.com/wbajzek/arduino-arpeggiator/blob/master/arpeggiator.ino
/////////////////////////////////////////////////////////////////////////////////////
void ARP_AdvanceStepByPattern(unsigned char type, unsigned char stepmax)
{
  // bool arpUp;
  static bool arpUp;
  /* Monotonic position counter for index-remapping patterns (Conv/Divg). Kept in [0,stepmax)
     by modulo so it never indexes aChordPlay out of range even if stepmax shrinks. */
  static unsigned char patternPos;

  // no note, quit the function
  if (arpNoteCount == 0)
  {
    return;
  }

  // single note, repeat it
  if (arpNoteCount == 1)
  {
    ++aStep;
    if (aStep > (stepmax - 1))
      aStep = 0;
  }

  //  // 2 notes, alternate whatever pattern is
  //  if (arpNoteCount == 2)
  //  {
  //    ++aStep;
  //    if (aStep == 2)
  //    {
  //      aStep = 0;
  //    }
  //  }

  // there start some pattern arrangemnts
  if (arpNoteCount > 1)
  {
    switch (type)
    {
      case 0: // playorder // OK 0.99i
        ++aStep;
        if (aStep >= stepmax)
          aStep = 0;
        break;

      case 1: // up // OK 0.99i
        ++aStep;
        if (aStep >= stepmax)
          aStep = 0;
        break;

      case 2: //down //OK 0.99i
        if (aStep == 0)
        {
          aStep = stepmax - 1;
          //          while (aChordPlay[aStep][0] == 0)
          //          {
          //            --aStep;
          //          }
        }
        else
        {
          --aStep;
        }
        break;

      case 3: // bounce OK 0.99i
        if (arpUp)
        {
          ++aStep;
        }
        else
        {
          if (aStep == 0)
          {
            ++aStep;
            arpUp = true;
          }
          else
          {
            --aStep;
            arpUp = false;
          }
        }
        if (aStep == stepmax ) // if not -1 it plays stepmax twice (for UpDn)
        {
          --aStep;
          --aStep;
          arpUp = false;
        }
        break;


      case 4: // updown OK 0.99i
        if (arpUp)
        {
          if (aStep == stepmax - 1)
          {
            //--aStep;
            arpUp = false;
          }
          else
            ++aStep;
        }
        else
        {
          if (aStep == 0)
          {
            arpUp = true;
            aStep = aStep;
          }
          else
            --aStep;
        }
        break;

      case 5: // random OK 0.99k
        aStep = random(0, stepmax); // 0..stepmax-1: random() upper bound is exclusive, so pass stepmax to include the top note
        break;

      case 6: // Conv: converge / outside-in (low, high, 2nd-low, 2nd-high, ... center last)
        ++patternPos;
        if (patternPos >= stepmax)
          patternPos = 0;
        {
          unsigned char half = (unsigned char)(patternPos >> 1);
          aStep = (patternPos & 1) ? (unsigned char)((stepmax - 1) - half) : half;
        }
        break;

      case 7: // BncD: down-up bounce, endpoints played once (mirror of Bnce)
        if (!arpUp) // descending
        {
          if (aStep == 0)
          {
            ++aStep;
            arpUp = true;
          }
          else
            --aStep;
        }
        else // ascending
        {
          ++aStep;
          if (aStep >= stepmax)
          {
            aStep = (stepmax >= 2) ? (unsigned char)(stepmax - 2) : 0;
            arpUp = false;
          }
        }
        break;

      case 8: // DnUp: down-up bounce, endpoints played twice (mirror of UpDn)
        if (!arpUp) // descending
        {
          if (aStep == 0)
            arpUp = true; // hold at bottom one tick, then climb
          else
            --aStep;
        }
        else // ascending
        {
          if (aStep >= (unsigned char)(stepmax - 1))
            arpUp = false; // hold at top one tick, then fall
          else
            ++aStep;
        }
        break;

      case 9: // Divg: diverge / inside-out (center first, expanding to the edges: mirror of Conv)
        ++patternPos;
        if (patternPos >= stepmax)
          patternPos = 0;
        {
          unsigned char rev = (unsigned char)((stepmax - 1) - patternPos);
          unsigned char half = (unsigned char)(rev >> 1);
          aStep = (rev & 1) ? (unsigned char)((stepmax - 1) - half) : half;
        }
        break;

      default: // add more motifs, Up by default
        ++aStep;
        if (aStep >= stepmax)
          aStep = 0;
        break;
    }

    /* Safety net: any pattern that underflows (unsigned --aStep -> 255) or overshoots stepmax
       lands back at 0 so aChordPlay[aStep] is always in range. */
    if (aStep >= stepmax)
      aStep = 0;
  }
}
