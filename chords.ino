/*
   chords memory functinn based on Alpha Juno
   3 memories available, picth & velocity are saved

*/
#include "Midi.h"
#include "device.h"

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
static unsigned char chordSize[3]; // note count per slot; index with chordmem - 1 (chordmem is CHORDS_MEM1..3)
#define CHORDS_MEM0 0 // NULL
#define CHORDS_MEM1 1
#define CHORDS_MEM2 2
#define CHORDS_MEM3 3
bool learningChord;

///////////////////////////////////////////////////////////////////
// initialisation of chords
///////////////////////////////////////////////////////////////////
void initChords(void)
{
  for (unsigned char i = 0; i < 3; i++)
  {
    for (unsigned char j = 0; j < 6; j++)
    {
      for (unsigned char k = 0; k < 2; k++)
      {
        chordsMemoArray[i][j][k] = 0; //defaultChord[j][k];
      }
    }
  }

  for (unsigned char i = 0; i < 3; i++)
    chordSize[i] = 0;

  learningChord = false;
}

///////////////////////////////////////////////////////////////////
// status
///////////////////////////////////////////////////////////////////
bool learnChord(bool state)
{
  // active ON when KEY1 is pressed and OFF on first noteOff received
  // used by display to show * or o

  //learningChord = !learningChord;
  return state;
}

///////////////////////////////////////////////////////////////////
// empty chords
///////////////////////////////////////////////////////////////////
void CLEAN_CHORD(unsigned char chordmem)
{

  for (unsigned char i = 0; i < 6; i++) {
    LEARN_CHORD(0, 0, MIDI_CHANNEL, chordmem, true);
  }

  //  for (unsigned char i = 0; i < 3; i++)
  //    chordSize[chordmem] = 1;
}

///////////////////////////////////////////////////////////////////
// populate chords
///////////////////////////////////////////////////////////////////
void LEARN_CHORD(byte pitch, byte velocity, byte channel, unsigned char chordmem, bool status)
{
  static unsigned char chordPosition;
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
    //print whole array sorted :
    Serial.println(F("sorted chordsMemoArray[] : "));
    for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) {
      Serial.print(F("cm")); Serial.print(chordmem, DEC); Serial.print(F(" ")); Serial.print(F("/chordPosition = ")); Serial.print(i, DEC); Serial.print(F(" ")); Serial.print(F("/pitch = ")); Serial.print(chordsMemoArray[chordSlotIndex][i][0], DEC); Serial.print(F(" ")); Serial.print(F("/velocity = ")); Serial.println(chordsMemoArray[chordSlotIndex][i][1], DEC);
    }
#endif

    // rapport harmonique des differents membres du tableau :
    /* // Alpes Machines method
      for (unsigned char i = chordPosition + 1; i > 0; --i) { // for (int i = 10; i > 0; --i) {
      unsigned char newPitch = chordsMemoArray[chordSlotIndex][i - 1][0] - chordsMemoArray[chordSlotIndex][0][0];
      chordsMemoArray[chordSlotIndex][i - 1][0] = newPitch;
      }
    */
    // Roland Juno2 method
    signed char transposition = 60 - chordsMemoArray[chordSlotIndex][0][0]; // to bring the recorded chord back to center C4
    for (unsigned char i = chordSize[chordSlotIndex] + 1; i > 0; --i) { // for (int i = 10; i > 0; --i) {
      unsigned char newPitch = chordsMemoArray[chordSlotIndex][i - 1][0] - chordsMemoArray[chordSlotIndex][0][0];
      chordsMemoArray[chordSlotIndex][i - 1][0] = newPitch - transposition;
    }
    
#if DEBUG_CHORDM
    //print whole array sorted :
    Serial.println(F("sorted chordsMemoArray[] -> rapport harmonique : "));
    for (unsigned char i = 0; i < chordSize[chordSlotIndex]; i++) {
      Serial.print(F("cm")); Serial.print(chordmem, DEC); Serial.print(F(" ")); Serial.print(F("/chordPosition = ")); Serial.print(i, DEC); Serial.print(F(" ")); Serial.print(F("/pitch = ")); Serial.print(chordsMemoArray[chordSlotIndex][i][0], DEC); Serial.print(F(" ")); Serial.print(F("/velocity = ")); Serial.println(chordsMemoArray[chordSlotIndex][i][1], DEC);
    }
#endif

    // reset for next time by a noteOff msg
    transposition = 0; // reset
    chordPosition = 0;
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
