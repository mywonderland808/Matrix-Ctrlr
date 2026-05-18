/* read a rotary encoder with/without interrupts
   Encoder hooked up with common to GROUND,
   encoder0PinA to pin 2, encoder0PinB to pin 4 (or pin 3 see below)
   it does matter which encoder pin you use for A or C, set accordingly mainEncoder( ; )

   uses Arduino pullups on A & C channel outputs
   turning on the pullups saves having to hook up resistors
   to the A & B channel outputs

  https://www.arduino.cc/en/Reference/AttachInterrupt
*/

#include "softpanel.h"
#include <Encoder.h>
#include "define.h"
#include "lcd.h"

//#define ENCODER_DO_NOT_USE_INTERRUPTS
Encoder mainEncoder(2, 3); // encoder pin A and C. B to ground

signed char incrementer = 0; // value sent to various functions
long position  = -999; // track the encoder

bool encoderClic;
bool previousEncoderClic;

static void Encoder_TestModeShowRow1(const __FlashStringHelper *label)
{
  lcd.setCursor(0, 1);
  lcd.print(label);
}

/////////////////////////////////////////////////////////
// ENCODER MANAGEMENT
/////////////////////////////////////////////////////////
void encoder() // Woohoo!!!! it works :)
{
  static signed char encSmooth; // several *clics* of the encoder are needed to increment/decrement (nicer touch feel)
  long newPos = mainEncoder.read(); // reading encoder position

  if (newPos != position) {
    if (encoder_inverted) // if Encoder has D-shaft
    {
      if (position < newPos) { // CW turn
        --encSmooth; // count CCW turns
        if (encSmooth == 0 - SMOOTHING_ENCODER) {
          incrementer = -1; // at -(encSmoothING_ENCODER)'s counts send decrementer
          encSmooth = 0; // and reset count
        }
        else
          incrementer = 0; // set a null incrementer
      }

      if (position > newPos) { // CCW turn
        ++encSmooth;
        if (encSmooth == 0 + SMOOTHING_ENCODER) {
          incrementer = 1; // send incrementer
          encSmooth = 0;
        }
        else
          incrementer = 0;
      }
    }
    else // encoder has knurled shaft
    {
      if (position > newPos) { // CCW turn
        --encSmooth; // count CCW turns
        if (encSmooth == 0 - SMOOTHING_ENCODER) {
          incrementer = -1; // at -(encSmoothING_ENCODER)'s counts send decrementer
          encSmooth = 0; // and reset count
        }
        else
          incrementer = 0; // set a null incrementer
      }

      if (position < newPos) { // CW turn
        ++encSmooth;
        if (encSmooth == 0 + SMOOTHING_ENCODER) {
          incrementer = 1; // send incrementer
          encSmooth = 0;
        }
        else
          incrementer = 0;
      }
    }

    if (incrementer != 0) { // we only send +1 or 1 value, null is useless
      if (inTest && testModeInteractive)
      {
        /* Panel label: CW = +. incrementer sign follows encoder_inverted (EEPROM), not shaft direction. */
        const bool turnedClockwise =
            encoder_inverted ? (incrementer < 0) : (incrementer > 0);
        Encoder_TestModeShowRow1(turnedClockwise ? F("ENC +               ") : F("ENC -               "));
      }
      else
      {
        // NB : using Shift button we could set a new value to encSmoothING_ENCODER to increment faster
        SoftPanel_Handler(-1, incrementer); // no pin
        app_flags.Display_ENC_Req = 1; // update display
      }
    }
    position = newPos; // update position

#if DEBUG_encoder
    Serial.println(F("encoder() "));
    Serial.print(incrementer); Serial.print(F(" Position = ")); Serial.println(position);
    Serial.println ();
#endif
  }
}

/////////////////////////////////////////////////////////
// ENCODER CLIC management (use pull up)
/////////////////////////////////////////////////////////
void Encoder_Clic() // OK it works 15/12/2016
{
  // scan
  if (digitalRead(encoderClicPin) == HIGH)
    encoderClic = false; // pull up
  else
    encoderClic = true;

#if DEBUG_encoder
  if (encoderClic != previousEncoderClic)
  {
    Serial.print(F("encoderClic = ")); Serial.println(encoderClic, DEC);
  }
#endif

  // behaviour
  if (encoderClic != previousEncoderClic) // state has changed
  {
    if (encoderClic) // do something when we push only
    {
      if (inTest && testModeInteractive)
        Encoder_TestModeShowRow1(F("ENC *               "));
      else
        SoftPanel_Handler(SOFT_EDIT_ENC_CLIC, 0);
    }
  }
  previousEncoderClic = encoderClic;
}
