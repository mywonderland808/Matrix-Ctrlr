#include "ui_arp.h"
#include "arp.h"
#include "seq.h"
#include "device.h"
#include "Midi.h"

#define seqLengthMAX 32

/* Patch RAM stores seqLength 0 as "unset" (see Default_ArpParameters[19]); sequence[][] still holds preset data — play the full 32-step row. Recorded lengths 1..32 shorten the loop; clamp garbage. */
static unsigned char SeqPlaybackSteps(void)
{
  if (seqLength > seqLengthMAX)
    return seqLengthMAX;
  if (seqLength == 0)
    return seqLengthMAX;
  return seqLength;
}

/* Ring step index for lookahead/advance; avoids sequence[32] out-of-bounds at step 31. */
static unsigned char SeqWrappedNext(unsigned char step)
{
  unsigned char span = SeqPlaybackSteps();
  return (step + 1 >= span) ? 0 : (unsigned char)(step + 1);
}
// https://programmingelectronics.com/tutorial-24-multi-dimensional-arrays-aka-matrix-old-version/
// default seq pattern :
const unsigned char Default_Sequence[10][32][2] PROGMEM = { /* Encoder 1..10 → rows [0..9]; encoder 0 = patch snapshot (not stored here). */
  { /* Preset index 0 — chromatic fragment + rests (legacy label "NULL"). */
    {60, 100}, // step16
    {60, 128}, //
    {59, 100}, //
    {59, 128}, //
    {57, 100}, //
    {57, 128}, //
    {55, 100}, //
    {55, 128}, //

    {53, 100}, // step24
    {53, 128}, //
    {52, 100}, //
    {52, 128}, //
    {50, 100}, //
    {50, 128}, //
    {48, 100}, //
    {0, 0}, // step31

    {48, 100}, // step0
    {48, 128}, //
    {50, 100}, //
    {50, 128}, //
    {52, 100}, //
    {52, 128}, //
    {53, 100}, //
    {53, 128}, //

    {55, 100}, // step8
    {55, 128}, //
    {57, 100}, //
    {57, 128}, //
    {59, 100}, //
    {59, 128}, //
    {60, 100}, //
    {0, 0} //
  },
  { // BASIC — preset index 1
    {48, 100}, // step0
    {48, 128}, //
    {50, 100}, //
    {50, 128}, //
    {52, 100}, //
    {52, 128}, //
    {53, 100}, //
    {53, 128}, //

    {55, 100}, // step8
    {55, 128}, //
    {57, 100}, //
    {57, 128}, //
    {59, 100}, //
    {59, 128}, //
    {60, 100}, //
    {0, 0}, //

    {60, 100}, // step16
    {60, 128}, //
    {59, 100}, //
    {59, 128}, //
    {57, 100}, //
    {57, 128}, //
    {55, 100}, //
    {55, 128}, //

    {53, 100}, // step24
    {53, 128}, //
    {52, 100}, //
    {52, 128}, //
    {50, 100}, //
    {50, 128}, //
    {48, 100}, //
    {0, 0} // step31
  },
  { // Halloween - J.Carpenter (1978) — preset index 2
    {48, 80}, // step0
    {41, 80}, //
    {41, 80}, //
    {48, 80}, //
    {41, 80}, //
    {41, 80}, //
    {49, 80}, //
    {41, 80}, //

    {48, 80}, // step8
    {41, 80}, //
    {41, 80}, //
    {48, 80}, //
    {41, 80}, //
    {41, 80}, //
    {49, 80}, //
    {41, 80}, //

    {46, 80}, // step16
    {39, 80}, //
    {39, 80}, //
    {46, 80}, //
    {39, 80}, //
    {39, 80}, //
    {47, 80}, //
    {39, 80}, //

    {46, 80}, // step24
    {39, 80}, //
    {39, 80}, //
    {46, 80}, //
    {39, 80}, //
    {39, 80}, //
    {47, 80}, //
    {39, 80} // step31
  },
  // more below
  { // Billie Jean - M.Jackson — preset index 3
    {67, 53}, // step0
    {60, 128},
    {62, 50}, //
    {60, 128},
    {65, 39}, //
    {60, 128},
    {67, 45}, //
    {60, 128},
    {65, 49}, //
    {60, 128},
    {62, 51}, //
    {60, 128},
    {60, 55}, //
    {60, 128},
    {62, 50}, //
    {60, 128},

    {67, 53}, // step16 (repeat first half)
    {60, 128},
    {62, 50}, //
    {60, 128},
    {65, 39}, //
    {60, 128},
    {67, 45}, //
    {60, 128},
    {65, 49}, //
    {60, 128},
    {62, 51}, //
    {60, 128},
    {60, 55}, //
    {60, 128},
    {62, 50}, //
    {60, 128}

  },
  { // Thriller - M.Jackson — preset index 4
    {60, 104}, // step0
    {60, 128}, //
    {62, 82 }, //
    {62, 128}, //
    {65, 86 }, //
    {65, 128}, //
    {67, 104}, //
    {67, 128}, //

    {62, 104}, // step8
    {0, 0}, //
    {0, 0}, //
    {50, 74}, //
    {0, 0}, //
    {0, 0}, //
    {0, 0}, //
    {62, 74}, //

    {60, 104}, // step16
    {60, 128}, //
    {62, 82 }, //
    {62, 128}, //
    {65, 86 }, //
    {65, 128}, //
    {67, 104}, //
    {67, 128}, //

    {62, 104}, // step24
    {0, 0}, //
    {0, 0}, //
    {50, 74}, //
    {0, 0}, //
    {0, 0}, //
    {0, 0}, //
    {62, 74} //

  },
  { // I feel love - G.Moroder — preset index 5
    {48, 57},
    {48, 52},
    {48, 54},
    {48, 55},
    {55, 62},
    {55, 62},
    {58, 54},
    {58, 55},

    {48, 57},
    {48, 52},
    {48, 54},
    {48, 55},
    {55, 62},
    {55, 62},
    {58, 54},
    {58, 55},

    {53, 57},
    {53, 52},
    {53, 54},
    {53, 55},
    {60, 62},
    {60, 62},
    {63, 54},
    {63, 55},

    {55, 57},
    {55, 52},
    {55, 54},
    {55, 55},
    {62, 62},
    {62, 62},
    {65, 54},
    {65, 55}
  },

  { // Moskow disko - Telex — preset index 6
    {55, 65 }, // step0
    {55, 59 }, //
    {53, 49 }, //
    {53, 42 }, //
    {55, 51 }, //
    {55, 50 }, //
    {53, 53 }, //
    {53, 54 }, //

    {55, 57 }, // step8
    {55, 64 }, //
    {53, 67 }, //
    {55, 46 }, //
    { 0, 0}, //
    { 0, 0}, //
    { 0, 0}, //
    { 0, 0}, //

    {58, 46 }, // step16
    {58, 41 }, //
    {55, 59 }, //
    {55, 57 }, //
    {58, 55 }, //
    { 0, 0}, //
    { 0, 0}, //
    { 0, 0}, //

    {60, 41  }, // step24
    {60, 46 }, //
    {58, 34 }, //
    {58, 39 }, //
    {60, 67 }, //
    { 0, 0}, //
    { 0, 0}, //
    { 0, 0} // step31
  },

  { // Fame bassline — preset index 7
    {36, 80}, // step0
    {36, 80}, //
    {36, 97}, //
    {36, 80}, //
    {36, 80}, //
    {36, 80}, //
    {48, 97}, //
    {48, 80}, //

    {36, 80}, // step8
    {36, 80}, //
    {36, 80}, //
    {36, 80}, //
    {48, 80}, //
    {48, 97}, //
    {48, 80}, //
    {48, 80}, //

    {36, 80}, // repeat
    {36, 80}, //
    {36, 97}, //
    {36, 80}, //
    {36, 80}, //
    {36, 80}, //
    {48, 97}, //
    {48, 80}, //

    {36, 80}, //
    {36, 80}, //
    {36, 80}, //
    {36, 80}, //
    {48, 80}, //
    {48, 97}, //
    {48, 80}, //
    {48, 80}, //

  },
  /* Preset index 8: Matrix-1000 bass demo — 32 steps; rests {0,0}; ties velocity 128 same pitch (SEQ limits). */
  {
    {36, 95}, {36, 128}, {0, 0}, {43, 92}, {0, 0}, {41, 94}, {41, 128}, {0, 0},
    {39, 93}, {0, 0}, {44, 96}, {44, 128}, {43, 94}, {0, 0}, {41, 95}, {41, 128},
    {36, 96}, {0, 0}, {38, 93}, {38, 128}, {43, 94}, {43, 128}, {0, 0}, {41, 92},
    {39, 93}, {39, 128}, {0, 0}, {44, 95}, {36, 97}, {36, 128}, {0, 0}, {43, 94},
  },
  /* Preset index 9: Matrix-1000 lead demo — pairs preset 8; rests/ties same SEQ rules as preset 8. */
  {
    {60, 88}, {60, 128}, {64, 86}, {64, 128}, {67, 92}, {0, 0}, {65, 87}, {65, 128},
    {64, 89}, {0, 0}, {60, 85}, {62, 88}, {62, 128}, {65, 90}, {67, 91}, {67, 128},
    {69, 89}, {0, 0}, {67, 87}, {65, 86}, {64, 88}, {64, 128}, {62, 87}, {0, 0},
    {60, 90}, {65, 88}, {69, 92}, {67, 128}, {65, 89}, {64, 128}, {62, 86}, {60, 91},
  }

};

// sequence pattern populated with zeros :
unsigned char sequence[32][2]; //
unsigned char sequenceOrig[32][2]; //
unsigned char seqNbr;

void SeqPreset_MigrateArpOrigIfLegacyBankstick(unsigned char bankstick_marker_byte)
{
  if (bankstick_marker_byte == SEQ_PRESET_BANKSTICK_LAYOUT_MARKER)
    return;
  unsigned char sn = ArpParametersOrig[9];
  if (sn <= 9)
    ArpParametersOrig[9] = (unsigned char)(sn + 1);
  else if (sn == 10)
    ArpParametersOrig[9] = 0;
}
unsigned char seqLength;
unsigned char seqRecStep;
unsigned char seqPlayStep;
unsigned char seqOption; // false, rest or tie
unsigned char seqTick;
byte TrspB;
bool ui_seqRec; // true or false, used in router.c and in ui_arp.ino
bool ui_seqPlay; // true or false, used in router and ui_arp
bool seqTriggerActive; // sequencer trigger using note On/Off
bool seqTriggerKeyHeld; // trigger key currently held while sequence plays
unsigned char seqSpeed; // 0 - 255
unsigned char sGate;
unsigned char playSeqTrigger[4]; // pitch, velo, channel, seqOption provided by NoteOn in router.ino
byte seqLastSoundingNote = 255; // pitch of the note the SEQ most recently sent NoteOn for; 255 = none
signed char skipSeqStep;
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// NOTA recording a sequence :
//    1 : initialise the sequence when you press the 'rec mode' button
//    2 : fill the array by entering pitches with your keyboard on the right midi channel (need a routing in router while noteOn/Off}
//    3 : define the length by the quantity of received pitches
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////



/////////////////////////////////////////////////////////////////////////////////////////
// sequence Reset (or Init)
/////////////////////////////////////////////////////////////////////////////////////////
void Init_Seq(void)
{
  MIDI1.sendControlChange(123, 0, MIDI_CHANNEL); // all notes off msg
  seqLastSoundingNote = 255;

  //  seqSpeed = 3;

  // reset to default array
  for (unsigned char i = 0; i < 32; ++i)
  {
    sequence[i][0] = pgm_read_byte_near(&Default_Sequence[1][i][0]);
    sequence[i][1] = pgm_read_byte_near(&Default_Sequence[1][i][1]);
  }

  /* Logical length 0 until first step is recorded; buffer still holds default pattern. */
  seqLength = 0;
  seqRecStep = 0;

#if DEBUG_SEQ
  Serial.println(F("sequence init"));
  SerialPrintSeq();
#endif
}

/////////////////////////////////////////////////////////////////////////////////////////
// Load default seq
/////////////////////////////////////////////////////////////////////////////////////////
void DefaultSeq_Load(unsigned char index)
{
  MIDI1.sendControlChange(123, 0, MIDI_CHANNEL); // all notes off msg
  seqLastSoundingNote = 255;

  if (index == SEQ_PRESET_PATCH_SNAPSHOT)
  {
    for (unsigned char i = 0; i < 32; ++i)
    {
      sequence[i][0] = sequenceOrig[i][0];
      sequence[i][1] = sequenceOrig[i][1];
    }
    seqLength = ArpParametersOrig[19];
    if (seqLength > seqLengthMAX)
      seqLength = seqLengthMAX;
    seqRecStep = 0;

#if DEBUG_SEQ
    Serial.println(F("DefaultSeq_Load(patch snapshot)"));
    SerialPrintSeq();
#endif
    return;
  }

  unsigned char flash_row = 0;
  if (index >= 1 && index <= SEQ_PRESET_ENCODER_MAX)
    flash_row = (unsigned char)(index - 1);
  /* Else garbage index: row 0 (same as encoder slot 1). */

  for (unsigned char i = 0; i < 32; ++i)
  {
    sequence[i][0] = pgm_read_byte_near(&Default_Sequence[flash_row][i][0]);
    sequence[i][1] = pgm_read_byte_near(&Default_Sequence[flash_row][i][1]);
  }

  /* Do not touch seqSpeed: caller's clock div must stay in sync with the SEQ page. */

  /* Factory preset: full 32-step pattern is musically meaningful. */
  seqLength = 32;
  seqRecStep = 0;

#if DEBUG_SEQ
  Serial.println(F("DefaultSeq_Load()"));
  SerialPrintSeq();
#endif
}

/////////////////////////////////////////////////////////////////////////////////////////
// print sequence array on serial port (DEBUG)
/////////////////////////////////////////////////////////////////////////////////////////
void SerialPrintSeq(void)
{
#if DEBUG_SEQ
  Serial.println(F("SeqStack = {"));
  for (unsigned char i = 0; i < 32; ++i)
  {
    Serial.print(F("(")); Serial.print(sequence[i][0], HEX); Serial.print(F(",")); Serial.print(sequence[i][1], HEX); Serial.print(F("),"));

  }
  Serial.println(F("};"));
  Serial.print(F("SeqLength : ")); Serial.println(seqLength, DEC);
  Serial.println();

#endif
}

/////////////////////////////////////////////////////////////////////////////////////
// Populate the sequnce array with pitch, velocity and seqOption (rest or tie)
//////////////////////////////////////////////////////////////////////////////////////
void Rec_Seq(byte pitch, byte velo, byte channel, unsigned char opt) // 0.97a is good, everything works to fill the array
{

  if (ui_seqRec && (channel == MIDI_CHANNEL)) // if we record the sequence and receive on right channel
  {
    // we can't play sequence
    ui_seqPlay = false;

    // passing from play to Rec does reset the sequence to 128 : LATER

    // passing from play to Rec does reset seqLength to zero : LATER

    // each time is called that function :
    // we receive notes to populate the sequence array :
    // notice that seqRecStep starts at 0
    sequence[seqRecStep][0] = pitch; // 1st element is note number
    sequence[seqRecStep][1] = velo; // 2nd element is velocity of that note,rest or tie
    //  sequence[seqRecStep][2] = opt; // TO EDIT LATER and replace by false, rest or tie i.e 0, 1 or 2

    // you added a note to the sequence, i.e that its sequence length increments for the next loop
    ++seqRecStep;
    seqLength = seqRecStep;

    if (seqRecStep > 32) {
      Init_Seq();
      seqRecStep = 0;
      seqLength = 0;
    }

#if DEBUG_SEQ
    SerialPrintSeq();
#endif

    // update display lcd :
    if (SoftPanel.Mode == Arp) UI_Display_Arp();
  }
  else
    return;
}
/////////////////////////////////////////////////////////////////////////////////////////
// insert fake element in Seq Array (silent note) or Tie (liaison)
/////////////////////////////////////////////////////////////////////////////////////////
void Insert_SeqRest(unsigned char param)
{
#if DEBUG_SEQ
  Serial.print(F("param = ")); Serial.println(param, DEC);
#endif

  if (ui_seqRec ) // if we record the sequence and receive on right channel
  {
    // we can't play sequence
    ui_seqPlay = false;


    sequence[seqRecStep][0] = 60; // 1st element is note number
    sequence[seqRecStep][1] = param; // 2nd element is velocity of that note, rest or tie i.e 0, 1 or 2

    //sequence[seqRecStep][2] = param; // TO EDIT LATER and replace by false,
    // you added a note to the sequence, i.e that its sequence length increments for the next loop
    ++seqRecStep;
    seqLength = seqRecStep;

    if (seqRecStep > 32) {
      Init_Seq();
      seqRecStep = 0;
      seqLength = 0;
    }

#if DEBUG_SEQ
    SerialPrintSeq();
#endif

    // update display lcd :
    if (SoftPanel.Mode == Arp) UI_Display_Arp();
  }
}

/////////////////////////////////////////////////////////////////////////////////////////
// used to play the seq
/////////////////////////////////////////////////////////////////////////////////////////
static void SEQ_SendNoteOffForStep(unsigned char stepIndex)
{
  if (stepIndex >= SeqPlaybackSteps())
    return;

  unsigned char stepVelocity = sequence[stepIndex][1];
  if (stepVelocity == 0 || stepVelocity > 127)
    return;

  unsigned char transposedPitch = sequence[stepIndex][0] - sequence[0][0] + playSeqTrigger[0]
      + ((ui_TrspB << 2) + (ui_TrspB << 3) - 36);
  MatrixDevice_SendNoteOff(device, transposedPitch, 0, MIDI_CHANNEL);
  if (arp_send_notes)
    MIDI3.sendNoteOff(transposedPitch, 0, MIDI_CHANNEL);
}

void UI_Seq_StopPlayback(void)
{
  seqTriggerActive = false;
  playSeqTrigger[3] = true;
  seqTick = 0;

  SEQ_ReleaseSoundingNote();
  SEQ_SendNoteOffForStep(seqPlayStep);

  seqPlayStep = 0;
  skipSeqStep = 0;

  if (seqTriggerKeyNote != 255)
    SEQ_SetTriggerFromKeyEvent(seqTriggerKeyNote, 0, MIDI_CHANNEL, false);

  seqTriggerKeyHeld = false;
  seqTriggerKeyNote = 255;
}

void UI_Seq_StopPlaybackFromLatch(void)
{
  UI_Seq_StopPlayback();
}

static void SEQ_ReleaseSoundingNote(void)
{
  if (seqLastSoundingNote == 255)
    return;

  MatrixDevice_SendNoteOff(device, seqLastSoundingNote, 0, MIDI_CHANNEL);
  if (arp_send_notes)
    MIDI3.sendNoteOff(seqLastSoundingNote, 0, MIDI_CHANNEL);
  seqLastSoundingNote = 255;
}

void SEQ_SetTriggerFromKeyEvent(byte pitch, byte velocity, byte channel, bool type)
{
  if (ui_seqPlay && (channel == MIDI_CHANNEL))
  {
    // we can't record :
    ui_seqRec = false;

    /* Retrigger: new NoteOn while sequence already running.
       Send NoteOff only for the specific pitch the SEQ last played, so ARP and
       other voices on the same channel are left untouched. */
    if (type && seqTriggerKeyHeld)
      SEQ_ReleaseSoundingNote();

    /* Sequencer trigger is monophonic: latch while trigger key is held, release on NoteOff. */
    seqTriggerKeyHeld = type ? true : false;

#if DEBUG_SEQ
    Serial.print(F("seqTriggerKeyHeld = ")); Serial.println(seqTriggerKeyHeld);
#endif

    seqTick = 0; // reset du sequencer tick

    playSeqTrigger[0] = pitch;
    playSeqTrigger[1] = velocity;
    playSeqTrigger[2] = channel;
    playSeqTrigger[3] = type; // = seqTrig (note on/off = true/false)

    // update display lcd :
    //if (SoftPanel.Mode == Arp) UI_Display_Arp();

  }
  else
    return;
}


/////////////////////////////////////////////////////////////////////////////////////////////
// similar to ARP(), called on each tick of the clock 0xf9 (int or ext)
/////////////////////////////////////////////////////////////////////////////////////////////
void SEQ_PlayFromClockTick(void)
{
  //unsigned char lastPlayedSeqStep=0;
  // static unsigned char sGate;
  static unsigned char skipBack;

  if (seqTick == 0) // == 0
  {
#if DEBUG_SEQTIK
    Serial.print(F("seqTick = ")); Serial.println( seqTick);
#endif

    // update parameters :
    sGate = seqSpeed;
    TrspB = ui_TrspB;
    seqPlayStep = seqPlayStep + skipSeqStep;

    // extract an elemnt E contained in sequence, and play it as NoteOn
    // after a certain delay (matches the resolution):
    if (ui_seqPlay && seqTriggerActive)
    {
      if (seqPlayStep >= SeqPlaybackSteps())
        seqPlayStep = 0;
      //MatrixDevice_SendNoteOn(device, sequence[seqPlayStep][0], sequence[seqPlayStep][1], MIDI_CHANNEL); // sequence[seqPlayStep][1] as velocity // works in 0.97b when not using rest/tie parameter
      // new model with triggers:
      // pitch = Seq[i] - Seq[0] + trigger
      // idem velocity,
      // same channel but we could extract from trigger[3]
      if (sequence[seqPlayStep][1] == 0)
      {
        // skip do nothing
      }
      else if (sequence[seqPlayStep][1] > 127) // if a silent note or a  tie
      {
        // do nothing
        // if >127 increment a var skipback that you will use in the note off instezad of step-1
        ++skipBack;
      }
      else // else normal note
      {
        SEQ_ReleaseSoundingNote();
        seqLastSoundingNote = sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36);
        MatrixDevice_SendNoteOn(device, seqLastSoundingNote, sequence[seqPlayStep][1] - sequence[0][1] + playSeqTrigger[1], MIDI_CHANNEL);
        if (arp_send_notes)
        {
          MIDI3.sendNoteOn(seqLastSoundingNote, sequence[seqPlayStep][1] - sequence[0][1] + playSeqTrigger[1], MIDI_CHANNEL);
        }

      }
      // update display lcd on every running step (note/rest/tie), otherwise alternating ties make Len look like 1,3,5...
      if (SoftPanel.Mode == Arp && SoftPanel.Page == SOFT_PAGE2) {
        app_flags.Display_ARP_Req = 1;
        //UI_Display_Arp(); // slows emitted BPM too much: 115 instead of 120 -> use flag instead
      }
#if DEBUG_SEQ
      Serial.print(F("seqPlayStep = ")); Serial.println(seqPlayStep, DEC); Serial.println();
      Serial.print(F("play_Seq de seq.ino NteOn interface 1 :: pitch: $")); Serial.print(sequence[seqPlayStep][0], HEX); Serial.print(F(" velo: $")); Serial.print(sequence[seqPlayStep][1], HEX); Serial.print(F(" channel: $")); Serial.println (MIDI_CHANNEL, HEX);

#endif
    }
  }

  // before we reach the gate time, we remove our finger from the key, so we need to kill the last note played (or it will sustain) :
  // kill last resting note when latching Key
  if (ui_seqPlay && (playSeqTrigger[3] == false))
  {
    if (seqPlayStep >= SeqPlaybackSteps())
      seqPlayStep = 0;
    //if it was a tie note, get previous pitch and send note off
    if (sequence[seqPlayStep][1] > 127)
    {
      MatrixDevice_SendNoteOff(device, sequence[seqPlayStep - skipBack][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
      if (arp_send_notes)
      {
        MIDI3.sendNoteOff(sequence[seqPlayStep - skipBack][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
      }
    }
    else if (sequence[seqPlayStep][1] != 0)
    {
      MatrixDevice_SendNoteOff(device, sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
      if (arp_send_notes)
      {
        MIDI3.sendNoteOff(sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
      }
    }
    else
    {
      // it was a silent so do nothing
    }

    // chnage state of released trigger
    playSeqTrigger[3] = true;
    // reset seq step to beginning
    seqPlayStep = 0;
    skipSeqStep = 0; //reset

#if DEBUG_SEQ
    Serial.print(F("seqPlayStep = ")); Serial.println(seqPlayStep, DEC); Serial.println();
    Serial.print(F("kill last resting note when latching Key, pitch = $"));
    Serial.print(sequence[seqPlayStep][0], HEX); Serial.print(F(" velo = $")); Serial.print(sequence[seqPlayStep][1], HEX); Serial.print(F(" channel = $")); Serial.println (MIDI_CHANNEL, HEX);
#endif
  }

  // we reach gate time :
  if (seqTick == sGate) // can be modulated by seqSpeed (= 6) || (playSeqTrigger[3] == false)
  {
#if DEBUG_SEQTIK
    Serial.print(F("seqTick = ")); Serial.println( seqTick);
#endif
    // extract an element E contained in sequence array, and play it as NoteOff after a delay corresponding to sGate
    if (ui_seqPlay && seqTriggerActive)
    {
      if (seqPlayStep >= SeqPlaybackSteps())
        seqPlayStep = 0;
      unsigned char seq_next = SeqWrappedNext(seqPlayStep);
      if ((sequence[seqPlayStep][1] == 0) || (sequence[seq_next][1] > 127)) // rest or next step is tie (wrapped ring)
      {
        // do nothing
      }
      else if (sequence[seqPlayStep][1] > 127) // if it's a 'tie'
      {
        // play pitch of previous note with a zero velocity
        MatrixDevice_SendNoteOff(device, sequence[seqPlayStep - skipBack][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
        if (arp_send_notes)
        {
          MIDI3.sendNoteOff(sequence[seqPlayStep - skipBack][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
        }
        // reset counter
        skipBack = 0;
      }
      else // play note off normally
      {
        MatrixDevice_SendNoteOff(device, sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), sequence[seqPlayStep][1] - sequence[0][1] + playSeqTrigger[1], MIDI_CHANNEL);
        if (arp_send_notes)
        {
          MIDI3.sendNoteOff(sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), sequence[seqPlayStep][1] - sequence[0][1] + playSeqTrigger[1], MIDI_CHANNEL);
        }
      }

      // chnage state of released trigger
      playSeqTrigger[3] = true;
      // increment next step to play :
      ++seqPlayStep;
      skipSeqStep = 0; // reset
      if (seqPlayStep >= SeqPlaybackSteps())
        seqPlayStep = 0;
#if DEBUG_SEQ
      Serial.print(F("seqPlayStep = ")); Serial.println(seqPlayStep, DEC); Serial.println();
      Serial.print(F("play_Seq de seq.ino NteOff interface 1 :: pitch: $")); Serial.print(sequence[seqPlayStep][0], HEX); Serial.print(F(" velo: $")); Serial.print(sequence[seqPlayStep][1], HEX); Serial.print(F(" channel: $")); Serial.println (MIDI_CHANNEL, HEX);
#endif
    }
  }

  // increment the tick of seq
  ++seqTick;

  // loop reset :
  if (seqTick == (sGate + sGate)) // modulated by ui_aSpeed (=24) arp_div[arp_div_index] // no! note length is fixed and reset occurs at double. work on gates instead
  {
    seqTick = 0;
  }

}

/////////////////////////////////////////////////////////////////////////////////////////////
// similar to ARP(), called on each tick of the clock 0xf9 (int or ext)
/////////////////////////////////////////////////////////////////////////////////////////////
void SEQ_PlayFromGateEdge(bool gateHigh)
{
  //unsigned char lastPlayedSeqStep=0;
  // static unsigned char sGate;
  static unsigned char skipBack;

  if (gateHigh == true) // play noteOn
  {
#if DEBUG_SEQTIK
    Serial.print(F("seqTick = ")); Serial.println( seqTick);
#endif

    // update parameters :
    sGate = seqSpeed = 0;
    TrspB = ui_TrspB;

    seqPlayStep = seqPlayStep + skipSeqStep;

    // extract an elemnt E contained in sequence, and play it as NoteOn
    // after a certain delay (matches the resolution):
    if (ui_seqPlay && seqTriggerActive)
    {
      //      // increment next step to play :
      ++seqPlayStep;
      skipSeqStep = 0; // reset
      if (seqPlayStep >= SeqPlaybackSteps())
        seqPlayStep = 0;
      //MatrixDevice_SendNoteOn(device, sequence[seqPlayStep][0], sequence[seqPlayStep][1], MIDI_CHANNEL); // sequence[seqPlayStep][1] as velocity // works in 0.97b when not using rest/tie parameter
      // new model with triggers:
      // pitch = Seq[i] - Seq[0] + trigger
      // idem velocity,
      // same channel but we could extract from trigger[3]
      if (sequence[seqPlayStep][1] == 0)
      {
        // skip do nothing
      }
      else if (sequence[seqPlayStep][1] > 127) // if a silent note or a  tie
      {
        // do nothing
        // if >127 increment a var skipback that you will use in the note off instezad of step-1
        ++skipBack;
      }
      else // else normal note
      {
        SEQ_ReleaseSoundingNote();
        seqLastSoundingNote = sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36);
        MatrixDevice_SendNoteOn(device, seqLastSoundingNote, sequence[seqPlayStep][1] - sequence[0][1] + playSeqTrigger[1], MIDI_CHANNEL);
        if (arp_send_notes)
        {
          MIDI3.sendNoteOn(seqLastSoundingNote, sequence[seqPlayStep][1] - sequence[0][1] + playSeqTrigger[1], MIDI_CHANNEL);
        }

      }
      // update display lcd on every running step (note/rest/tie), otherwise alternating ties make Len look like 1,3,5...
      if (SoftPanel.Mode == Arp && SoftPanel.Page == SOFT_PAGE2) {
        app_flags.Display_ARP_Req = 1;
        //UI_Display_Arp(); // slows emitted BPM too much: 115 instead of 120 -> use flag instead
      }
#if DEBUG_SEQ
      Serial.print(F("seqPlayStep = ")); Serial.println(seqPlayStep, DEC); Serial.println();
      Serial.print(F("play_Seq de seq.ino NteOn interface 1 :: pitch: $")); Serial.print(sequence[seqPlayStep][0], HEX); Serial.print(F(" velo: $")); Serial.print(sequence[seqPlayStep][1], HEX); Serial.print(F(" channel: $")); Serial.println (MIDI_CHANNEL, HEX);

#endif
    }
  }

  // before we reach the gate time, we remove our finger from the key, so we need to kill the last note played (or it will sustain) :
  // kill last resting note when latching Key
  if (ui_seqPlay && (playSeqTrigger[3] == false))
  {
    if (seqPlayStep >= SeqPlaybackSteps())
      seqPlayStep = 0;
    //if it was a tie note, get previous pitch and send note off
    if (sequence[seqPlayStep][1] > 127)
    {
      MatrixDevice_SendNoteOff(device, sequence[seqPlayStep - skipBack][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
      if (arp_send_notes)
      {
        MIDI3.sendNoteOff(sequence[seqPlayStep - skipBack][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
      }
    }
    else if (sequence[seqPlayStep][1] != 0)
    {
      MatrixDevice_SendNoteOff(device, sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
      if (arp_send_notes)
      {
        MIDI3.sendNoteOff(sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
      }
    }
    else
    {
      // it was a silent so do nothing
    }

    // chnage state of released trigger
    playSeqTrigger[3] = true;
    // reset seq step to beginning
    seqPlayStep = 0;
    skipSeqStep = 0; //reset

#if DEBUG_SEQ
    Serial.print(F("seqPlayStep = ")); Serial.println(seqPlayStep, DEC); Serial.println();
    Serial.print(F("kill last resting note when latching Key, pitch = $"));
    Serial.print(sequence[seqPlayStep][0], HEX); Serial.print(F(" velo = $")); Serial.print(sequence[seqPlayStep][1], HEX); Serial.print(F(" channel = $")); Serial.println (MIDI_CHANNEL, HEX);
#endif
  }

  // we reach gate time :
  if (gateHigh == false) // play noteOff
  {
#if DEBUG_SEQTIK
    Serial.print(F("seqTick = ")); Serial.println( seqTick);
#endif
    // extract an element E contained in sequence array, and play it as NoteOff after a delay corresponding to sGate
    if (ui_seqPlay && seqTriggerActive)
    {
      if (seqPlayStep >= SeqPlaybackSteps())
        seqPlayStep = 0;
      unsigned char seq_next = SeqWrappedNext(seqPlayStep);
      if ((sequence[seqPlayStep][1] == 0) || (sequence[seq_next][1] > 127)) // rest or next step is tie (wrapped ring)
      {
        // do nothing
      }
      else if (sequence[seqPlayStep][1] > 127) // if it's a 'tie'
      {
        // play pitch of previous note with a zero velocity
        MatrixDevice_SendNoteOff(device, sequence[seqPlayStep - skipBack][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
        if (arp_send_notes)
        {
          MIDI3.sendNoteOff(sequence[seqPlayStep - skipBack][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), 0, MIDI_CHANNEL);
        }
        // reset counter
        skipBack = 0;
      }
      else // play note off normally
      {
        MatrixDevice_SendNoteOff(device, sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), sequence[seqPlayStep][1] - sequence[0][1] + playSeqTrigger[1], MIDI_CHANNEL);
        if (arp_send_notes)
        {
          MIDI3.sendNoteOff(sequence[seqPlayStep][0] - sequence[0][0] + playSeqTrigger[0] + ((TrspB << 2) + (TrspB << 3) - 36), sequence[seqPlayStep][1] - sequence[0][1] + playSeqTrigger[1], MIDI_CHANNEL);
        }
      }

      // chnage state of released trigger
      playSeqTrigger[3] = true;

#if DEBUG_SEQ
      Serial.print(F("seqPlayStep = ")); Serial.println(seqPlayStep, DEC); Serial.println();
      Serial.print(F("play_Seq de seq.ino NteOff interface 1 :: pitch: $")); Serial.print(sequence[seqPlayStep][0], HEX); Serial.print(F(" velo: $")); Serial.print(sequence[seqPlayStep][1], HEX); Serial.print(F(" channel: $")); Serial.println (MIDI_CHANNEL, HEX);
#endif
    }
  }
}
