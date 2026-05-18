#include "din.h"
#include "lcd.h"
#include "device.h"
#include "define.h"
#include "chaosmatrix.h"
#include "pots.h"
#include "softpanel.h"
#include "ui_softkey_semantics.h"
#include "Display.h"
#include "seq.h"
#include "ui_patch.h"

static bool button_state[NBR_BUTTON]; // button state
static bool old_button_state[NBR_BUTTON];
static unsigned char butt;

void ReadDigital_BootStabilize(void)
{
  SR.Button_LatchInputs();
  for (unsigned char pinIndex = 0; pinIndex < NBR_BUTTON; ++pinIndex)
  {
    unsigned char latched = SR.Button_Pin_FromLatched(pinIndex);
    button_state[pinIndex] = latched;
    old_button_state[pinIndex] = latched;
  }
  butt = 0;
}

bool DIN_TestModeKeysHeld(void)
{
  return button_state[DIN_F1] && button_state[DIN_F2];
}

bool DIN_TestModeExitKeysHeld(void)
{
  return button_state[DIN_KEY2] && button_state[DIN_KEY3] && button_state[DIN_KEY4];
}

/* INC/DEC use MIDI activity LEDs in test mode (ConfigMap maps both to DOUT_LED31). */
static unsigned char DIN_TestModeLedPin(unsigned char dinPin)
{
  switch (dinPin)
  {
    case DIN_INC:
      return DOUT_ACTIVITY2;
    case DIN_DEC:
      return DOUT_ACTIVITY;
    case DIN_PAGE:
      return DOUT_PAGE;
    default:
    {
      unsigned char ledPin = DIN_ConfigMap[dinPin].dout_pin;
      return (ledPin < NBR_LED) ? ledPin : DOUT_NULLPIN;
    }
  }
}

static void DIN_TestModeSetButtonLed(unsigned char dinPin, unsigned char on)
{
  unsigned char ledPin = DIN_TestModeLedPin(dinPin);
  if (ledPin < NBR_LED)
    LED_HardwarePinWrite(ledPin, on);
}

static void DIN_TestModeShowButtonLcd(unsigned char dinPin, unsigned char pressed)
{
  lcd.setCursor(0, 1);
  lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(DinDescription[dinPin]))));
  lcd.print(F(" "));
  lcd.print(pressed ? F("*") : F("."));
  lcd.print(F("   "));
}

static byte din_pin;
static byte din_pin_value;

///////////////////////////////////////////////////////////
// lecture des tact switch (digital)
///////////////////////////////////////////////////////////
void ReadDigital(void)
{
  static unsigned char din_latched[NBR_BUTTON];
  unsigned char firstRead;
  unsigned char secondRead;

  /* One SR latch per main-loop pass; scan one button per pass (butt wraps at NBR_BUTTON). */
  SR.Button_LatchInputs();
  for (unsigned char pinIndex = 0; pinIndex < NBR_BUTTON; ++pinIndex)
    din_latched[pinIndex] = SR.Button_Pin_FromLatched(pinIndex);

  /* Read twice from latched state; accept only when both samples match (debounce). */
  firstRead = din_latched[butt];
  secondRead = din_latched[butt];

  if (firstRead == secondRead) // if double reading is same result
  {
    button_state[butt] = firstRead;

    // Enter test mode if F1 + F2 held during boot (before first loop clears booting).
    if (booting && !inTest && DIN_TestModeKeysHeld())
    {
      TestMode();
    }

#if DEBUG_SRIO
    if (firstRead == 1) // "pressed"
    {
      Serial.print(F("butt ")); Serial.print(butt, DEC); Serial.print(F("  "));  Serial.print(button_state[butt]);
    }

    if (SR.Button_Pin_Read(butt)) // see bug
    {
      Serial.print(F("/ buggy butt ")); Serial.print(butt, DEC); Serial.print(F("  "));
      Serial.println( SR.Button_Pin_Read(butt));
    }
#endif
  }

  __asm__("nop\n\t"); // wait ...

  DIN_NotifyChange();

  // increment for next loop
  butt++;

  if (butt == NBR_BUTTON ) // reset
  {
    butt = 0;
  }
}

////////////////////////////////////////////////////////////
// notify state change in Din modules
////////////////////////////////////////////////////////////
void DIN_NotifyChange(void)
{
  if (button_state[butt] != old_button_state[butt]) { // has Button state changed ?
    // Don't forget to hold the state of the button for next time :
    old_button_state[butt] = button_state[butt];

    din_pin = butt;
    din_pin_value = button_state[butt];

#if DEBUG_din
    // print something like : Din-0-### value
    Serial.print(F("DIN_NotifyChange()"));
    Serial.print(F("Din-"));
    Serial.print(din_pin);
    Serial.print(F(":"));
    Serial.println(din_pin_value);
#endif

    if (inTest)
    {
#if DEBUG_din
      Serial.print(F("din : ")); Serial.print(din_pin); Serial.print(F(" "));
      Serial.println(din_pin_value ? F("*") : F("."));
#endif
      if (testModeInteractive)
        DIN_TestModeShowButtonLcd(din_pin, din_pin_value);
      DIN_TestModeSetButtonLed(din_pin, din_pin_value);
    }
    else
    {
      if ((din_pin_value == true) && (DIN_ConfigMap[din_pin].group != BUTGRP_IGNORE))
      { // if button pressed == 1 && not in IGNORE mode
        switch (DIN_ConfigMap[din_pin].group)
        {
          case BUTGRP_LIVE:
            LivePanel_DinHandler(din_pin);
            LivePanel_DisplayDin(din_pin);
#if DEBUG_din
            Serial.println("btngrp live");
#endif
            break;

          case BUTGRP_SOFT:
            {
              const unsigned char is_key_row = DIN_IsSoftKeyRowPin(din_pin);
              /* INC/DEC on Arp SEQ page: no-op when neither record nor play — skip momentary LED. */
              const unsigned char arp_seq_incdec_noop =
                  (unsigned char)((din_pin == DIN_INC || din_pin == DIN_DEC) && SoftPanel.Mode == Arp
                                  && SoftPanel.Page == SOFT_PAGE2 && !ui_seqRec && !ui_seqPlay);
              /* KEY1..5: activity only if handler reports real action (after SoftPanel_Handler). */
              if (!is_key_row && !arp_seq_incdec_noop)
              {
                unsigned char previous_layer = LED_GetWriteLayer();
                LED_SetWriteLayer(LED_LAYER_ACTIVITY);
                DOUT_PinSet(DIN_ConfigMap[din_pin].dout_pin, 1);
                LED_SetWriteLayer(previous_layer);
                // Non-key-row soft buttons need immediate press-time visual feedback.
                LED_Commit();
              }
              {
                enum PanelMode_t mode_before = SoftPanel.Mode;
                unsigned char page_before = SoftPanel.Page;
                signed char incdec_step = SoftPanel_IncDecAsEncoderStep(din_pin);
                unsigned char route_pin = din_pin;
                signed char route_enc = 0;
                if (incdec_step != 0)
                {
                  route_pin = SOFTPANEL_PIN_NONE;
                  route_enc = incdec_step;
                }
                SoftPanel_Handler(route_pin, route_enc);
                {
                  const unsigned char transitioned_mode_or_page =
                      (unsigned char)(SoftPanel.Mode != mode_before || SoftPanel.Page != page_before);
                  /* Real menu transitions must redraw immediately even during temp-message lock,
                     otherwise ResetTmpMsg() can restore the previous mode/page. */
                  if (transitioned_mode_or_page)
                    SoftPanel_DisplayHandler();
                  else if (!UI_TempMessageActive())
                  {
                    /* Here transitioned_mode_or_page is false, so Page == page_before; no need for page compare. */
                    if (app_flags.Display_DIN_Req)
                      SoftPanel_DisplayHandler();
                    else if (din_pin == DIN_PAGE)
                      SoftPanel_RefreshPageLed();
                    else
                      SoftPanel_DisplayHandler();
                  }
                }
              }
              if (is_key_row && SoftPanel.SoftKeyFxAck)
              {
                unsigned char previous_layer = LED_GetWriteLayer();
                LED_SetWriteLayer(LED_LAYER_ACTIVITY);
                DOUT_PinSet(DIN_ConfigMap[din_pin].dout_pin, 1);
                LED_SetWriteLayer(previous_layer);
                LED_Commit();
              }
            }
#if DEBUG_din
            Serial.println("btngrp soft");
#endif
            break;

          case BUTGRP_DEVICE:
            Device_Select(din_pin);
#if DEBUG_din
            Serial.println("btngrp device");
#endif
            break;

          case BUTGRP_SHIFT:
            if (din_pin == DIN_SHIFT)
            {
              Shift = SHIFT_VALUE; // set Shift to 1
              SoftPanel_DisplayHandler(); // PAGE LED may depend on Shift (terminal page hint)
            }
            if (din_pin == DIN_ALT)
            {
              ++Alt;
              if (Alt > ALT_VALUE) Alt = 0; // toggle ALT
              if (SoftPanel.Mode == Patch)
              {
                UI_Patch_RefreshDisplayName();
                UI_Display_Patch();
              }
            }
#if DEBUG_din
            Serial.print("Shift="); Serial.println(Shift);
            Serial.print("Alt="); Serial.println(Alt);
            Serial.println();
#endif
            break;
          //
          //          case BUTGRP_TRIG:
          //            !trigger;
          //#if DEBUG_TRIG
          //            Serial.print("trigger = "); Serial.println(trigger);
          //#endif
          //            break;

          default:
            break;
        }
      }
      else if ((din_pin_value == 0) && (DIN_ConfigMap[din_pin].group == BUTGRP_SHIFT))
      {
        if (din_pin == DIN_SHIFT)
        {
          Shift = 0; // reset Shift to zero only when Shift button is released
          SoftPanel_DisplayHandler(); // PAGE LED may depend on Shift (terminal page hint)
        }
#if DEBUG_din

        Serial.print("Shift="); Serial.println(Shift);
        Serial.print("Alt="); Serial.println(Alt);
        Serial.println();
#endif
      }
      else if ((din_pin_value == 0) && (DIN_ConfigMap[din_pin].group == BUTGRP_SOFT))
      {
        /* Release momentary ACTIVITY overlay. PAGE steady state lives on TOGGLE via mode_has_subpages()
           (see SoftPanel_DisplayHandler / SoftPanel_RefreshPageLed); refresh so release never leaves PAGE dark. */
        unsigned char previous_layer = LED_GetWriteLayer();
        LED_SetWriteLayer(LED_LAYER_ACTIVITY);
        DOUT_PinSet(DIN_ConfigMap[din_pin].dout_pin, 0);
        LED_SetWriteLayer(previous_layer);
        if (din_pin == DIN_PAGE)
          SoftPanel_RefreshPageLed();
        else
          LED_Commit();
      }
      else
      {
        // nop
      }
      //
    }
  }
}

////////////////////////////////////////////////////////
// Hardware test loop (F1+F2 at boot): DIN/ADC/encoder feedback only.
////////////////////////////////////////////////////////
void TestMode(void)
{
  inTest = true;
  testModeInteractive = false;
  booting = 1;
  bootUiReadyMs = BOOT_UI_READY_INACTIVE;

  LED_ForceAllOff();

  Serial.println(F("TestMode()"));

  /* TestMode runs before Boot loads filter_ratio; EMA blend 0 freezes all pot reads. */
  ADC_LoadFilterRatioFromEeprom();

  LCD_Clear();
  /* Row 0: exit hint (fixed). Row 1: start prompt, then live feedback. */
  lcd.print(F("1. KEY1 ->TESTMODE  "));
  lcd.setCursor(0, 1);
  lcd.print(F("2. KEY2+3+4 ->REBOOT"));

  while (DIN_TestModeKeysHeld())
  {
    ReadDigital();
    ReadAnalog();
  }

  while (!button_state[DIN_KEY1])
  {
    ReadDigital();
    ReadAnalog();
  }

  while (button_state[DIN_KEY1])
  {
    ReadDigital();
    ReadAnalog();
  }

  ADC_PrimePotScan();
  ADC_SyncPotBaselines();

  testModeInteractive = true;
  lcd.setCursor(0, 0);
  lcd.print(F(" --- TEST MODE ---  "));
  lcd.setCursor(0, 1);
  lcd.print(F("                    "));

  for (;;)
  {
    ReadDigital();
    ReadAnalog();
    AIN_NotifyChange();
    encoder();
    Encoder_Clic();

    if (DIN_TestModeExitKeysHeld())
    {
      inTest = false;
      testModeInteractive = false;
      software_Reboot();
    }
  }
}
