//#include <cmios.h>
#include "chaosmatrix.h"
#include "softpanel.h"
#include "lcd.h"
#include "din.h"
#include "Midi.h"
//#include "patchnames.h"
#include "memo.h"
#include "ui_patch.h"
#include "device.h"
#include "define.h"
#include <LiquidCrystal.h>

unsigned char banksaved;
unsigned char programsaved;
unsigned char saved;
//static unsigned char cursor;
unsigned char ascii;


// for blinking characters
static unsigned char curseur;

/* Matrix-1000: only the first 200 user patches (bank 0 and 1, program 0-99 each) are RAM;
   higher banks are factory ROM. Matrix-6: use full bank range from define.h. */
static unsigned char edit_p3_store_bank_max(void)
{
  if (matrix_model == MATRIX_6)
    return uBANK_MAX;
  return 1;
}

static void edit_p3_clamp_store_target(void)
{
  unsigned char maximumStoreBankIndex = edit_p3_store_bank_max();
  if (banksaved > maximumStoreBankIndex)
    banksaved = maximumStoreBankIndex;
  if (programsaved > 99)
    programsaved = 99;
}

/*
  EDIT PAGE 1
  []  []   [ ]  []  []
  12345678901234567890
  SELECT EDIT GROUP
  LFO VCA ENV PRTA RMP

  EDIT PAGE 3
  []  []   [ ]  []  []
  12345678901234567890
  Save Mx buffer in
  Patch: B/PP     STORE
  KEY3/4 bank +/- enc scrolls B/P (wrap 99->next bn)
  M1000: bank 0-1 only (200 RAM)

   EDIT PAGE 2
   []  []   [ ]  []  []
   0123567890123567890
  	uOOO      ________
    <   >     editname
    o   o   *    *   o
*/

////////////////////////////////////////////////////////
// Display for edit
////////////////////////////////////////////////////////
void UI_Display_Edit (void)
{
  //  unsigned char i;

  switch (SoftPanel.Page) {

    case SOFT_PAGE1:
      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);			// off
      DOUT_PinSet1(DIN_ConfigMap[DIN_EDIT].dout_pin); 			// on
      DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);
      DOUT_PinSet0(DIN_ConfigMap[DIN_CFG].dout_pin);     // off

      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        LCD_CursorSet(0 + LCD_Offset);
        LCD_PrintCString(F("DCO FLT ENV KBD MTRX"));
        LCD_CursorSet(64 + LCD_Offset);
        LCD_PrintCString(F("LFO VCA ENV PRTA RMP"));
      }
      break;

    case SOFT_PAGE2: // name the patch

      /*
        EDIT PAGE 2
        []  []   [ ]  []  []
        01234567890123456789
        Set name w/ encoder:
         <  999  OBERHEIM >
            o    o    o
      */

      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);			// off
      DOUT_PinSet1(DIN_ConfigMap[DIN_EDIT].dout_pin); 			// on
      DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);
      DOUT_PinSet0(DIN_ConfigMap[DIN_CFG].dout_pin);     // off

      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("Set name w/ encoder:"));
        lcd.setCursor(1, 1);
        LCD_PrintChar(CHAR_DOWN);
        lcd.setCursor(18, 1);
        LCD_PrintChar(CHAR_UP);
        lcd.print(F(" "));
      }

      lcd.setCursor(4, 1);
      lcd.print(uBank[device]);
      lcd.print(uPatch[device]);
      if (uPatch[device] < 10) {
        lcd.setCursor(5, 1);
        lcd.print(F("0"));
      }

      lcd.setCursor(8, 1);
      for (unsigned char i = 0; i < 8; i++) {
        if (EditBuffer[device][i] < 0x20) // cf ASCII tables
          EditBuffer[device][i] = EditBuffer[device][i] + 0x40; // +64 (0x40) compatible with Matrix 1000 patch names
        else
          EditBuffer[device][i] = EditBuffer[device][i];
        LCD_PrintChar(EditBuffer[device][i]);
      }

      lcd.setCursor((unsigned char)(8 + curseur), 1);
      lcd.blink();
      break;

    /*
      EDIT PAGE 3
      []  []   [ ]  []  []
      01234567890123456789
      Save Mx buffer in
      Patch: B/PP     STORE
      Encoder: continuous B/P (99->+1 bank); M1000 RAM 200.
    */
    case SOFT_PAGE3: // Store edit buffer on Matrix (synth program slot)

      //      if (SoftPanel.IsNewPage) {
      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);      // off
      DOUT_PinSet1(DIN_ConfigMap[DIN_EDIT].dout_pin);       // off
      DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);
      DOUT_PinSet0(DIN_ConfigMap[DIN_CFG].dout_pin);     // off

      LCD_Clear();
      lcd.setCursor(0, 0);
      lcd.print(F("Save Mx buffer in"));
      lcd.setCursor(0, 1);
      lcd.print(F("Patch: "));
      LCD_PrintBCD1(banksaved);
      lcd.print(F("/"));
      if (programsaved < 10)
        lcd.print(F("0"));
      lcd.print(programsaved, DEC);
      //      }
      //
      //      LCD_PrintBCD2(uPatch[device]);
      //      if (uPatch[device] < 10) {
      //        lcd.setCursor(13, 1);
      //        LCD_PrintCString(F("0")); // place a zero here for values below 10
      //      }
      //      saved = 0;
      //  }
      //  //
      //      LCD_CursorSet(64 + LCD_Offset);
      //      LCD_PrintBCD1(banksaved);
      //      LCD_CursorSet(64 + 4 + LCD_Offset);
      //      LCD_PrintCString(F("store in"));
      //      LCD_PrintCString(F(":"));
      //      LCD_PrintBCD2(programsaved);
      //      if (programsaved < 10)
      //      {
      //        LCD_CursorSet(64 + 13 + LCD_Offset);
      //        LCD_PrintCString(F("0")); // place a zero here for values below 10
      //      }

      lcd.setCursor(15, 1);
      if (!saved)
        lcd.print(F("STORE"));
      else
        lcd.print(F(" OK "));
      //    }
      break;

    case SOFT_PAGE4: // wizard
      LCD_Clear();
      lcd.setCursor(0, 0);
      lcd.print(F("RANDOMIZE:          "));

      lcd.setCursor(0, 1);
      lcd.print(F("DCO FLT ENV  KBD LFO"));
      break;

    case SOFT_PAGE5: // wizard
      LCD_Clear();
      lcd.setCursor(0, 0);
      lcd.print(F("RANDOMIZE:          "));

      lcd.setCursor(0, 1);
      lcd.print(F("RMP MOD MTRX --- ---"));
      break;

    /*
      #if DEBUG_LCD
        case SOFT_PAGE4:
          LCD_Clear();

          lcd.setCursor(0, 0);
          lcd.print((char)ascii);
          lcd.setCursor(4, 0);
          lcd.print(F("CLEAR EEPROM"));

          lcd.setCursor(0, 1);
          lcd.print(ascii, DEC);
          lcd.setCursor(4, 1);
          lcd.print(F("Ext Int Init "));
          break;
      #endif
    */
    default:
      break;
  }
}

////////////////////////////////////////////////////////
// Handle for Edit
////////////////////////////////////////////////////////
void UI_Handle_Edit(void)
{

  //  static unsigned char cursor;

  if (SoftPanel.Page == SOFT_PAGE1)
  { //////////////////////////////////////////////////////////////////  PAGE 1 /////////
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE2;
        break;
    }
  }
  else if (SoftPanel.Page == SOFT_PAGE2) //////////////////////////////////////////////////////////////////  PAGE 2 /////////
  {
    if (curseur > 7)
      curseur = 0;

    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        lcd.noBlink();
        SoftPanel.Page = SOFT_PAGE3;
        banksaved  = uBank[device];
        programsaved = uPatch[device];
        edit_p3_clamp_store_target();
        saved = 0;
        break;

      case SOFT_EDIT_1: // "<-"
        if (curseur == 0)
          curseur = 7;
        else
          --curseur;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5: // "->"
        ++curseur;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_INC:
        ++EditBuffer[device][curseur];
        break;

      case SOFT_EDIT_DEC:
        --EditBuffer[device][curseur];
        break;

      case DIN_EDIT:
        SoftPanel.Page = SOFT_PAGE1;
        break;

      case SOFT_EDIT_ENC_CLIC:
        break;

      default:
        break;
    }

    // encoder
    curseur += encoderClic;
    if (curseur > 7)
      curseur = 0;

    // cursor 0 .. 8 : set name of the patch
    if (EditBuffer[device][curseur] >= 90) // limit letters to human readable range (cf ASCII table)
      EditBuffer[device][curseur] = 90;
    if (EditBuffer[device][curseur] < 32)
      EditBuffer[device][curseur] = 32;

    EditBuffer[device][curseur] += SoftPanel.EncoderValue;

    lcd.setCursor(8 + curseur, 1);
    lcd.blink();

  }

  else if  (SoftPanel.Page == SOFT_PAGE6) ////////////////////////////////////// PAGE6///////////////// temporary for lcd ascii test
  {
    ascii += SoftPanel.EncoderValue;

    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        break;

      case SOFT_EDIT_2:
        FORMAT_Memory(1);
        LCD_Clear();
        lcd.print(F("all 24LC512 cleared  "));
        elapsedTime = 0;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        FORMAT_Memory(2);
        LCD_Clear();
        lcd.print(F("intern EEPROM cleared"));
        elapsedTime = 0;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        FORMAT_Memory(3);
        LCD_Clear();
        lcd.print(F("4x24LC512 initiliased"));
        elapsedTime = 0;
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
  }
  else if  (SoftPanel.Page == SOFT_PAGE4) ////////////////////////////////////// PAGE4 /////////////////
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE5;
        break;

      case DIN_EDIT:
        SoftPanel.Page = SOFT_PAGE1;
        break;

      case SOFT_EDIT_1:
        WizardEditBuffer( device, 1);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        WizardEditBuffer( device, 2);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        WizardEditBuffer( device, 3);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        WizardEditBuffer( device, 4);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5:
        WizardEditBuffer( device, 5);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
  }
  else if  (SoftPanel.Page == SOFT_PAGE5) ////////////////////////////////////// PAGE5 /////////////////
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        break;

      case DIN_EDIT:
        SoftPanel.Page = SOFT_PAGE1;
        break;

      case SOFT_EDIT_1:
        WizardEditBuffer( device, 6);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        WizardEditBuffer( device, 7);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        WizardEditBuffer( device, 8);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
  }
  else
  { //////////////////////////////////////////////////////////////////  PAGE 3 /////////

    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE4;
#if DEBUG_LCD
        SoftPanel.Page = SOFT_PAGE6; // retour debut
#endif
        break;

      case SOFT_EDIT_3: // bank up
        {
          const unsigned char bmx = edit_p3_store_bank_max();
          if (banksaved >= bmx)
            banksaved = 0;
          else
            ++banksaved;
        }
        saved = 0;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: // bank down
        {
          const unsigned char bmx = edit_p3_store_bank_max();
          if (banksaved == 0)
            banksaved = bmx;
          else
            --banksaved;
        }
        saved = 0;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5:
        edit_p3_clamp_store_target();
        StoreEditBuffer(INTERFACE_SERIAL, banksaved, programsaved);
        if (matrix_model != MATRIX_6 && banksaved <= 1)
          Write_Patch_To_BS(device, banksaved, programsaved);
        saved = 1;
        SoftPanel_AckSoftKeyActivity();
        break;

      case DIN_EDIT:
        SoftPanel.Page = SOFT_PAGE1;
        break;
    }
    if (SoftPanel.EncoderValue != 0)
    {
      const unsigned char bmx = edit_p3_store_bank_max();
      const int nbanks = (int)bmx + 1;
      const int slots = nbanks * 100;
      long idx = (long)banksaved * 100L + (long)programsaved;
      idx += (long)SoftPanel.EncoderValue;
      idx %= (long)slots;
      if (idx < 0)
        idx += (long)slots;
      banksaved = (unsigned char)(idx / 100);
      programsaved = (unsigned char)(idx % 100);
      edit_p3_clamp_store_target();
      saved = 0;
    } // end if encoder
  } // end else page 3
}
