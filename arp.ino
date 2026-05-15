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
#include "ui_arp.h"
#include "din.h"
#include "device.h"
#include "define.h"
#include "chaosmatrix.h"

////////////////////////////////////
// Globals
////////////////////////////////////
byte mClock; // clock tick
byte playArpTrigger[4];
unsigned int ui_aSpeed;
unsigned char ui_aMotif;
unsigned char ui_aMltp;
unsigned char ui_aGroove;
unsigned char ui_aGate;      // duration of each arpegiated note
unsigned char ui_aOctave;    // transpose value
bool ui_aHold;

bool active_arp;
bool arpRoutingEnabled; // true when arpeggiator routes incoming MIDI notes
bool router_seq_tag;
bool arp_send_notes;
unsigned char pattern_number;

unsigned char arpNoteCount; // number of notes in aChord
byte aChord[8][2]; // 8 notes chord
const byte default_aChord[8][2] PROGMEM = {
  {0, 0},
  {0, 0},
  {0, 0},
  {0, 0},
  {0, 0},
  {0, 0},
  {0, 0},
  {0, 0}
};
byte aChordSorted[8][2]; // sorted chord
byte aChordPlay[128][2]; // played chord
byte aChordLatch[8][3]; // array to store notes to release when (un)latching
unsigned char latchCounter; // counter for latch release
unsigned char aTik;
unsigned char aGate;
unsigned char aDiv; // time division of the arp
unsigned char aStep;
unsigned char aOctave;
unsigned char aMltp = 1;
unsigned char aStepMax;
bool weakTap;
unsigned char aGroove;
unsigned char aPattern;
byte TrspA;
byte lastNote[4] = {0, 0, 0, 0};

unsigned char  ArpParameters[4][20]; // each device has its own ArpParameters[4][20]
unsigned char  ArpParametersOrig[20];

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
  {false, false, true},  // thru : arp_send_notes
  {0, 0, 1},  // grv
  {false, false, true}, // ui_aHold
  {ROUTER_SPLIT_FULL_KEYBED, 0, 2},  // MOD: default AxS (full keybed); A/S=1; S/A=2
  {59, 1, 126}, // ui_aSplit = 59; // B before C3
  {3, 0, 6},  //  ui_TrspA = 3
  {3, 0, 6},  //  ui_TrspB = 3
  {3, 0, 10}, // SEQ preset encoder: 0 = patch snapshot; 1..10 = factory flash rows 0..9 (default 3 = Halloween row)
  {0, 0, 5},  //  typ
  {5, 1, 96}, //  arp div index
  {1, 1,  4}, //  arp_mltp
  {3, 1, 95}, //  arpgate
  {0, 0, 3},  //  ui_aOctave 8va
  {0, 0, 1},  // seq toggle
  {false, false, true}, // active arp
  {false, false, true}, // active seq
  {3, 1, 47}, // seq speed max could be 96 (2mes)
  {0, 0, 32}, // seq Len stored in patch: 0 = no sequence, 1..32 = step count
};

//////////////////////////////////////////////////////////////////////////////////////
// fill ui_* with ArpParameters[device]
//////////////////////////////////////////////////////////////////////////////////////
void ArpParameters_Load(unsigned char device)
{
  // only work when device = A
  if (device != MATRIX_DEVICE_A)
    return; // quit

  else
  {
#if DEBUG_eeprom
    Serial.print(F("ArpParameters_Load(")); Serial.print(device + 0x0a, HEX); Serial.println(F(")"));
#endif

    // trick to compensate the problem of the eeprom reading while the arp hasn't been set previously (normal behaviour) :
    // arp[] has been loaded from eeprom, compare that the value is between min & max. if not set to default
    for (unsigned char k = 0; k < 20; ++k)
    {
      if ((ArpParametersOrig[k] < (pgm_read_byte_near (&Default_ArpParameters[k][1]))) || (ArpParametersOrig[k] > (pgm_read_byte_near (&Default_ArpParameters[k][2]))))
        ArpParametersOrig[k] = pgm_read_byte_near (&Default_ArpParameters[k][0]);
      else
        ArpParametersOrig[k]  = ArpParametersOrig[k]; // leave unchanged (useful line for later, like random or smtg)
    }

    for (unsigned char k = 0; k < 20; ++k)
      ArpParameters[device][k] = ArpParametersOrig[k];

    //initialise achord
    ARP_ResetChordStack();

    // load indiv arp.ino & ui_arp.ino variblaes with value array
    //systmClock = ArpParameters[device][0];
    bpm = ArpParameters[device][1]; uClock.setTempo(bpm);
    arp_send_notes = ArpParameters[device][2];
    ui_aGroove = ArpParameters[device][3];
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
    ui_toggleSeq = ArpParameters[device][15]; // not implemnted yet
    arpRoutingEnabled = ArpParameters[device][16];
    ui_seqPlay = ArpParameters[device][17];
    seqSpeed = ArpParameters[device][18];
    seqLength = ArpParameters[device][19];

    UI_Arp_EnforceMutualExclusiveArpSeqInFullKeybed();
  }
}

//////////////////////////////////////////////////////////////////////////////////////
// store ui_* into ArpParameters[device]
//////////////////////////////////////////////////////////////////////////////////////
void ArpParameters_Store(unsigned char device)
{
  // only do job when device = A
  if (device != MATRIX_DEVICE_A)
    return; // quit
  else
  {
#if DEBUG_eeprom
    Serial.print(F("ArpParameters_Store(")); Serial.print(device + 0x0a, HEX); Serial.println(F(")"));
#endif

    // store to Orig[] -> ArpParametersOrig[k] = ArpParameters[device][k] = ui*_;
    ArpParametersOrig[0 ] = ArpParameters[device][0] = systmClock ;// Clock source
    ArpParametersOrig[1 ] = ArpParameters[device][1] = bpm ;
    ArpParametersOrig[2 ] = ArpParameters[device][2] = arp_send_notes;
    ArpParametersOrig[3 ] = ArpParameters[device][3] = ui_aGroove ;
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
    ArpParametersOrig[15 ] = ArpParameters[device][15] = ui_toggleSeq;
    ArpParametersOrig[16 ] = ArpParameters[device][16] = arpRoutingEnabled ;
    ArpParametersOrig[17 ] = ArpParameters[device][17] = ui_seqPlay ;
    ArpParametersOrig[18 ] = ArpParameters[device][18] = seqSpeed ;
    ArpParametersOrig[19 ] = ArpParameters[device][19] = seqLength ;


    // then, store to bankstick : done in PATCH_Store() -> dataPage = ArpParametersOrig[k]
  }
}

//////////////////////////////////////////////////////////////////////////////////////
// Init the ui_*, ArpParameters[device] & ArpParametersOrig with Default_ArpParameters
//////////////////////////////////////////////////////////////////////////////////////
void ArpParameters_Init(unsigned char device)
{
  // only work when device = A
  if (device != MATRIX_DEVICE_A)
    return; // quit
  else
  {
#if DEBUG_eeprom
    Serial.print(F("ArpParameters_Init(")); Serial.print(device + 0x0a, HEX); Serial.println(F(")"));
#endif

    // copy default array
    for (unsigned char k = 0; k < 20; ++k)
    {
      ArpParameters[device][k] = ArpParametersOrig[k] = pgm_read_byte_near(&Default_ArpParameters[k][0]); // [k] instead of +k
    }

    // place values into various ui_var
    //systmClock = ArpParameters[device][0];
    bpm = ArpParameters[device][1]; uClock.setTempo(bpm);
    arp_send_notes = ArpParameters[device][2];
    ui_aGroove = ArpParameters[device][3];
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
    ui_toggleSeq = ArpParameters[device][15]; // not implemnted yet
    arpRoutingEnabled = ArpParameters[device][16];
    ui_seqPlay = ArpParameters[device][17];
    seqSpeed = ArpParameters[device][18];
    seqLength = ArpParameters[device][19];
  }
}

//////////////////////////////////////////////////////////////////////////////////////
// reset and clean the arp parameters with default & null values
//////////////////////////////////////////////////////////////////////////////////////
void ARP_GLOBAL_INIT(unsigned char device)
{
#if DEBUG_eeprom
  Serial.print(F("ARP_GLOBAL_INIT(")); Serial.print(device + 0x0a, HEX); Serial.println(F(")"));
#endif

  // only work when device = A
  if (device != MATRIX_DEVICE_A)
    return; // quit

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
  // only work when device = A
  if (device != MATRIX_DEVICE_A)
    return; // quit

  for (byte i = 0; i < 8; i++)
  {
    for (byte j = 0; j < 2; j++)
    {
      aChord[i][j] = 0;
    }
  }


#if DEBUG_ARP
  Serial.println(F("ARP_ResetChordStack()"));
#endif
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
void ARP_UpdateNoteStack(unsigned char pitch, unsigned char velocity, unsigned char channel, unsigned char type)
{
  // updating the notestack
  switch (type)
  {
    case 0: // noteOff
      // if hold (arp) is active and keys released, don't forward event to aChord
      if (ui_aHold)
      {
        // feed the arp latch  buffer to release notes later, and return
        ARP_CaptureLatchNoteOff(pitch, velocity, channel);
        return;
      }

      // remove element from aChord
      for (unsigned char i = 0; i < arpNoteCount; i++) // compare all ARP notes to find the NoteOff to remove
      {
        if (aChord[i][0] == pitch) // replace i-th note by i+1-th until end of array
        {
          for (unsigned char j = i; (j + 1) < arpNoteCount; j++)
          {
            aChord [j][0] = aChord [j + 1][0];
            aChord [j][1] = aChord [j + 1][1];
          }
          // decrease length
          --arpNoteCount; // there are null elements in the chord (arpNoteCount = 0)
          if (arpNoteCount == 255) arpNoteCount = 0;
          break; // return;
        }
      }
      break;

    case 1: // noteOn
      for (unsigned char i = 0; i < arpNoteCount; i++)
      {
        if (pitch == aChord[i][0])
        {
          aChord[i][0] = pitch; // overwrite Note already here
          aChord[i][1] = velocity;
          // don't increment chord length,
          // don't change order,
          // quit
          return;
        }
      }
      if (arpNoteCount < ARP_MAX_NOTES) // limit the quantity of notes in the chord buffer
      {
        // there is one more element in the Chord
        aChord[arpNoteCount][0] = pitch;
        aChord[arpNoteCount][1] = velocity;
        ++arpNoteCount; // there are arpNoteCount elements in the chord (at least one)
      }
      break;

    case 3: // HOLD Notes released (act like notesOff events)
      // remove element from aChord
      for (unsigned char i = 0; i < arpNoteCount; i++) // compare all ARP notes to find the NoteOff to remove
      {
        if (aChord[i][0] == pitch) // replace i-th note by i+1-th until end of array
        {
          for (unsigned char j = i; (j + 1) < arpNoteCount; j++)
          {
            aChord [j][0] = aChord [j + 1][0];
            aChord [j][1] = aChord [j + 1][1];
          }
          // decrease length
          --arpNoteCount; // there are null elements in the chord (arpNoteCount = 0)
          //if (arpNoteCount < 0) arpNoteCount = 0; <- warning: comparison is always false for unsigned type
          if (arpNoteCount == 255) arpNoteCount = 0;
          break; // return;
        }
      }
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

  /* Stack-cap applies to Note On only. Note Off must still run when arpNoteCount == ARP_MAX_NOTES so arp state clears. */
  if (type) {
    if (arpNoteCount >= ARP_MAX_NOTES)
      return;
    // we can't record :
    //   ui_seqRec = false;
    active_arp = true;
    if (arpNoteCount == 1)
    {
      aTik = 0; // reset arp tick at first note received
      weakTap = false;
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
  // https://openclassrooms.com/forum/sujet/ordonner-tableau-tableau-en-c
  // http://www.commentcamarche.net/forum/affich-22003423-langage-c-classement-ordre-croissant-decroi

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
    ///////////////////////////////////////////
    // trigger : 1st pass is not weak, 2nd pass is weak, and so on...
    if (aTik == (0 + aGroove * weakTap))
    {
      // update parameters :
      // aGroove = ui_aGroove;
      aDiv = arp_div_index;
      aGate = ui_aGate;
      aOctave = ui_aOctave;
      aMltp = ui_aMltp;
      aPattern = ui_aMotif;
      TrspA = ui_TrspA;
      aStepMax = arpNoteCount * (aOctave + 1) * aMltp; // define max aStep
      //if (aStepMax < 0) aStepMax = 0; <- arduino_modified_sketch_701809/arp.ino:519:20: warning: comparison is always false due to limited range of data type [-Wtype-limits]
      if (aStepMax == 255) aStepMax = 0;

#if DEBUG_ARPN
      Serial.println(F("ARP_PlayFromClockTick()"));
      Serial.print("aStepMax = "); Serial.println(aStepMax);
#endif

      // sort aChord
      ARP_BuildPlayableChord(aPattern, aStepMax, TrspA);
      // set the step
      // what to play ? aChordPlay ! new version with aChordsorted (0.99i)
      // to modulate by pattern : TO DO
      for (unsigned char j = 0; j <= aOctave; ++j) {
        for (unsigned char k = 1; k <= aMltp ; ++k) { // nbr of repeat
          for (unsigned char i = 0; i < arpNoteCount; ++i) {
            aChordPlay[(arpNoteCount * j * aMltp) + (i * aMltp + (k - 1))][0] = aChordSorted[i][0] + 12 * j; // k-1 because k starts at 1
            aChordPlay[(arpNoteCount * j * aMltp) + (i * aMltp + (k - 1))][1] = aChordSorted[i][1];
          }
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
      MIDI1.sendNoteOn(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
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

    ///////////////////////////////////////////
    // gate is ending (gate==0 = legato through full subdivision; NoteOff at aDiv boundary below)
    if (aGate > 0 && aTik == aGate)
    {
      //if(AB_ArpSeq_Cfg)
      MIDI1.sendNoteOff(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      if (arp_send_notes)
      {
        MIDI3.sendNoteOff(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
      }
      lastNote[0] = aChordPlay[aStep][0];
      lastNote[1] = aChordPlay[aStep][1];
      lastNote[2] = MIDI_CHANNEL;
      lastNote[3] = false; // no need to kill the note as it has just been done
      weakTap = !weakTap; // alternate strong/weak tap (for swing or groove)
      aGroove = ui_aGroove;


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
        MIDI1.sendNoteOff(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
        if (arp_send_notes)
        {
          MIDI3.sendNoteOff(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
        }
        lastNote[0] = aChordPlay[aStep][0];
        lastNote[1] = aChordPlay[aStep][1];
        lastNote[2] = MIDI_CHANNEL;
        lastNote[3] = false;
        weakTap = !weakTap;
        aGroove = ui_aGroove;
      }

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
    MIDI1.sendNoteOff(lastNote[0], lastNote[1], lastNote[2]);
    if (arp_send_notes)
    {
      MIDI3.sendNoteOff(lastNote[0], lastNote[1], lastNote[2]);
    }
    //active_arp = false;
    aTik = aStep = 0;
    ARP_ResetChordStack();
    lastNote[3] = false;
    weakTap = !weakTap; // alternate strong/weak tap (swing or groove)
    aGroove = ui_aGroove;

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
      //if (aStepMax < 0) aStepMax = 0; <- arduino_modified_sketch_701809/arp.ino:689:20: warning: comparison is always false due to limited range of data type [-Wtype-limits]
      if (aStepMax == 255) aStepMax = 0;

#if DEBUG_ARPN
      Serial.println(F("ARP_PlayFromGateEdge()"));
      Serial.print("aStepMax = "); Serial.println(aStepMax);
#endif

      // sort aChord
      ARP_BuildPlayableChord(aPattern, aStepMax, TrspA);

      // what to play ? aChordPlay ! new version with aChordsorted (0.99i)
      // to modulate by pattern : TO DO
      for (unsigned char j = 0; j <= aOctave; ++j) {
        for (unsigned char k = 1; k <= aMltp ; ++k) { // nbr of repeat
          for (unsigned char i = 0; i < arpNoteCount; ++i) {
            aChordPlay[(arpNoteCount * j * aMltp) + (i * aMltp + (k - 1))][0] = aChordSorted[i][0] + 12 * j; // k-1 because k starts at 1
            aChordPlay[(arpNoteCount * j * aMltp) + (i * aMltp + (k - 1))][1] = aChordSorted[i][1];
          }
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
      MIDI1.sendNoteOn(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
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
      MIDI1.sendNoteOff(aChordPlay[aStep][0], aChordPlay[aStep][1], MIDI_CHANNEL);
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
    MIDI1.sendNoteOff(lastNote[0], lastNote[1], lastNote[2]);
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
  if (latchCounter >= 8)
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
        MIDI1.sendNoteOff( aChordLatch[i][0], aChordLatch[i][1], aChordLatch[i][2] );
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
        aStep = random(0, stepmax - 1); // too easy ^^
        break;

      case 6: // 1>>3 not good
        if (arpUp)
          aStep += 2;
        else
          --aStep;

        arpUp = !arpUp;

        if (aChordPlay[aStep][0] == 0)
        {
          aStep = 0;
          arpUp = true;
        }
        break;

      case 9: // 1<<3 not good
        if (aChordPlay[aStep + 1][0] == 0) {
          aStep = 0;
          arpUp = true;
          return;
        }
        if (!arpUp)
          aStep += 2;
        else
          --aStep;

        arpUp = !arpUp;
        break;

      case 7: // bounce down completely bugged
        if (arpUp)
        {
          ++aStep;
          if (aStep > (stepmax - 1))
          {
            --aStep;
            --aStep;
            arpUp = false;
          }

        }
        else
        {
          //--aStep;
          if (aStep == 0)
          {
            aStep = stepmax - 1;
            arpUp = false;
          }
          else
          {
            --aStep;
            if (aStep == 0)
              arpUp = true;
          }
        }

        //return;
        break;

      case 8: // downup not good
        if (arpUp)
        {
          ++aStep;
          if (aStep > (stepmax - 1))
          {
            --aStep;
            //--aStep;
            arpUp = false;
          }
          if (aStep == 0) return; // 2nd pass

        }
        else
        {
          --aStep;
          if (aStep < 0)
          {
            aStep = stepmax - 1;
            arpUp = false;
          }
          else
          {
            //--aStep;
            if (aStep == 0)
            {
              // 1st pass
              arpUp = true;
            }
          }
        }

        //return;
        break;

      default: // add more motifs, Up by default
        ++aStep;
        if (aStep >= stepmax)
          aStep = 0;
        break;
    }
  }
}
