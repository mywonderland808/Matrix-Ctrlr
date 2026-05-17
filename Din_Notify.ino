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

    // enter test mode if DCO2 Pulse & F1 pressed
    if (booting && button_state[19] == true && button_state[1] == true)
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

    if (booting)
    {
      // test mode
#if DEBUG_din
      Serial.print(F("din : ")); Serial.print(din_pin); Serial.print(F(" "));
      if (din_pin_value)
        Serial.print(F("*"));
      else
        Serial.print(F("."));
      Serial.println();
#endif
      // display
      lcd.setCursor(0, 1);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(DinDescription[din_pin]))));
      lcd.print(F(" "));
      if (din_pin_value)
        lcd.print(F("*"));
      else
        lcd.print(F("."));
      lcd.print(F("   "));

      // led
      switch (din_pin)
      {
        case DIN_DCO1_CLICK:
          DOUT_PinSet(DOUT_DCO1_CLICK, din_pin_value);
          break;

        case DIN_DCO1_WAVE:
          DOUT_PinSet(DOUT_DCO1_WAVE, din_pin_value);
          break;

        case DIN_DCO1_PULSE:
          DOUT_PinSet(DOUT_DCO1_PULSE, din_pin_value);
          break;

        case DIN_DCO2_CLICK:
          DOUT_PinSet(DOUT_DCO2_CLICK, din_pin_value);
          break;

        case DIN_DCO2_WAVE:
          DOUT_PinSet(DOUT_DCO2_WAVE, din_pin_value);
          break;

        case DIN_DCO2_PULSE:
        case DIN_SW9 :
          DOUT_PinSet(DOUT_DCO2_PULSE, din_pin_value);
          break;

        case DIN_DCO_SYNC:
          DOUT_PinSet(DOUT_OSC_SYNC, din_pin_value);
          break;

        case DIN_LFO1_WAVESELECT:
          DOUT_PinSet(DOUT_LFO1_WAVESELECT, din_pin_value);
          break;

        case DIN_LFO2_WAVESELECT:
          DOUT_PinSet(DOUT_LFO2_WAVESELECT, din_pin_value);
          break;

        case DIN_OSCILLATORS:
          DOUT_PinSet(DOUT_DCO, din_pin_value);
          break;

        case DIN_FILTER:
          DOUT_PinSet(DOUT_FILTER, din_pin_value);
          break;

        case DIN_ENVELOPES:
          DOUT_PinSet(DOUT_ENV, din_pin_value);
          break;

        case DIN_KEYBOARD:
          DOUT_PinSet(DOUT_KBD, din_pin_value);
          break;

        case DIN_MATRIX:
          DOUT_PinSet(DOUT_MATRIXMOD, din_pin_value);
          break;

        case DIN_PAGE:
          // PAGE LED is owned by softpanel page-policy rendering.
          break;

        case DIN_PATCH:
          DOUT_PinSet(DOUT_PATCH_SELECT, din_pin_value);
          break;

        case DIN_EDIT:
          DOUT_PinSet(DOUT_EDIT, din_pin_value);
          break;

        case DIN_ARP:
          DOUT_PinSet(DOUT_ARP, din_pin_value);
          break;

        case DIN_CFG:
          DOUT_PinSet(DOUT_CFG, din_pin_value);
          break;

        case DIN_ALT:
          DOUT_PinSet(DOUT_ALT, din_pin_value);
          break;

        case DIN_SHIFT:
          DOUT_PinSet(DOUT_SHIFT, din_pin_value);
          break;

        case DIN_F1:
          DOUT_PinSet(DOUT_F1, din_pin_value);
          break;

        case DIN_F2:
          DOUT_PinSet(DOUT_F2, din_pin_value);
          break;

        case DIN_MATRIX_A:
          DOUT_PinSet(DOUT_MATRIX_A, din_pin_value);
          break;

        case DIN_MATRIX_B:
          DOUT_PinSet(DOUT_MATRIX_B, din_pin_value);
          break;

        case DIN_MATRIX_C:
          DOUT_PinSet(DOUT_MATRIX_C, din_pin_value);
          break;

        case DIN_MATRIX_D:
          DOUT_PinSet(DOUT_MATRIX_D, din_pin_value);
          break;

        case DIN_INC:
          DOUT_PinSet(DOUT_ACTIVITY2, din_pin_value);
          break;

        case DIN_DEC:
          DOUT_PinSet(DOUT_ACTIVITY, din_pin_value);
          break;

        default:
          break;
      }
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
// Test Mode on boot to test the hardware
////////////////////////////////////////////////////////
void TestMode(void)
{
  inTest = true;
  booting = 1;
  bootUiReadyMs = BOOT_UI_READY_INACTIVE;

  for (unsigned char i = 0; i < NBR_LED; ++i)
    SR.Led_Pin_Write(i, 0);

  Serial.println(F("TestMode()"));

  LCD_Clear();
  lcd.print(F(" --- TEST MODE ---  "));
  lcd.setCursor(0, 1);
  lcd.print(F("KEY2+3+4 = reboot   "));

  delay(255);

  for (;;) // endless loop to mimic loop()
  {
    ReadDigital();
    ReadAnalog();
    AIN_NotifyChange();

    if (button_state[8] && button_state[12] && button_state[13])
    {
      inTest = false;
      software_Reboot();
    }
  }
}
