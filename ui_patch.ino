
#include "chaosmatrix.h"
#include "softpanel.h"
#include "lcd.h"
#include "din.h"
#include "Midi.h"
#include "device.h"
#include "define.h"
#include "memo.h"
#include "factory_patch.h"
#include "ui_arp.h"
#include <EEPROM.h>

unsigned char uBank[4];
unsigned char uPatch[4];
unsigned char tBank; // browse cursor (encoder scroll); committed to u on ENC click
unsigned char tPatch;
unsigned char ProgramNumberReq;
unsigned char BankNumberReq;
unsigned char BankNumberDump;

// not enough memory so a single 128 bytes buffer for copy/paste :
/* [0..133]=patch, [134]=unisonDetune, [135]=type tag (1=EB 2=Arp 3=Seq) */
unsigned char copyBuffer[136];
static bool copy, paste;

static bool UI_Patch_PasteGuard(unsigned char expectedType)
{
  if (copyBuffer[135] != expectedType)
  {
#if DEBUG_patch
    Serial.print(F("UI_Patch_PasteGuard reject type="));
    Serial.print(copyBuffer[135], DEC);
    Serial.print(F(" expected="));
    Serial.println(expectedType, DEC);
#endif
    return false;
  }
  return true;
}

static void UI_Patch_MirrorPatchNavToCore(unsigned char bank, unsigned char patch)
{
  if (coreMirrorFlags & CORE_MIRROR_PATCH_NAV)
    MIDI_SendPatchNumber(INTERFACE_SERIAL3, bank, patch);
}

// Patch page 1: encoder scroll updates row 0 only (tBank/tPatch + name); ENC click loads slot into RAM/Matrix.
#define PATCH_SCROLL_PREVIEW_MS 5000UL
#define PATCH_SCROLL_POLL_TAIL_MS 1000UL
#define PATCH_SCROLL_POLL_INTERVAL_MS 50UL
static unsigned long patch_scroll_poll_window_end_ms = 0;
static unsigned long patch_scroll_preview_end_ms = 0;
static unsigned char patch_scroll_poll_snap_page = 255;

static bool UI_Patch_ScrollPreviewActive(void)
{
  return (millis() < patch_scroll_preview_end_ms)
      && (tBank != uBank[device] || tPatch != uPatch[device]);
}

static unsigned char ui_patch_slot_sync_valid[4];
static unsigned char ui_patch_slot_sync_bank[4];
static unsigned char ui_patch_slot_sync_patch[4];
static unsigned char ui_patch_name_disp_bank = 255;
static unsigned char ui_patch_name_disp_patch = 255;

/* Reads the global `device`; callers must ensure `device` is set to the intended
   context before calling (GET reply is handled on the replying Matrix UART). */
bool UI_Patch_RamSyncedWithDisplayedSlot(void)
{
  if (!ui_patch_slot_sync_valid[device])
    return false;
  return uBank[device] == ui_patch_slot_sync_bank[device]
      && uPatch[device] == ui_patch_slot_sync_patch[device];
}

void UI_Patch_MarkRamSyncedWithDisplayedSlot(unsigned char matrix_device)
{
  if (matrix_device > MATRIX_DEVICE_D)
    return;
  ui_patch_slot_sync_valid[matrix_device] = 1;
  ui_patch_slot_sync_bank[matrix_device] = uBank[matrix_device];
  ui_patch_slot_sync_patch[matrix_device] = uPatch[matrix_device];
}

void UI_Patch_InvalidateRamSlotSync(unsigned char matrix_device)
{
  if (matrix_device > MATRIX_DEVICE_D)
    return;
  ui_patch_slot_sync_valid[matrix_device] = 0;
}

void UI_Patch_SyncScrollSlotsFromLoaded(void)
{
  tBank = uBank[device];
  tPatch = uPatch[device];
}

void UI_Patch_CancelBrowsePreview(void)
{
  patch_scroll_preview_end_ms = 0;
  patch_scroll_poll_window_end_ms = 0;
  ui_patch_name_disp_bank = 255;
  ui_patch_name_disp_patch = 255;
  UI_Patch_SyncScrollSlotsFromLoaded();
}

static void UI_Patch_SendSelectedToMatrix(unsigned char selected_bank, unsigned char selected_patch)
{
  if (!localControl)
    return;

  if (matrix_model != MATRIX_6)
    MIDI_SetBank(INTERFACE_SERIAL, selected_bank);
  MIDI_SendPatchProgram(INTERFACE_SERIAL, selected_patch);
}

/* Row 0 only: bank/patch + name; row 1 untouched (temp messages stay visible). */
void UI_Patch_RedrawPage1Row0(void)
{
  unsigned char nameIndex;

  if (SoftPanel.Mode != Patch || SoftPanel.Page != SOFT_PAGE1)
    return;

  lcd.setCursor(0, 0);
  lcd.print(F("PATCH  "));
  switch (device) {
    case MATRIX_DEVICE_A:
      lcd.print(F("A"));
      break;
    case MATRIX_DEVICE_B:
      lcd.print(F("B"));
      break;
#if SOFTSERIAL_ENABLED
    case MATRIX_DEVICE_C:
      lcd.print(F("C"));
      break;
    case MATRIX_DEVICE_D:
      lcd.print(F("D"));
      break;
#endif
    default:
      break;
  }

  {
    unsigned char name_bank;
    unsigned char name_patch;
    bool show_rom_catalog_name;
    /* Preview only while browsing a different slot than loaded; not on boot (t was never synced). */
    bool patch_show_browse_preview = UI_Patch_ScrollPreviewActive();

    if (patch_show_browse_preview) {
      name_bank = tBank;
      name_patch = tPatch;
      LCD_PrintBCD1(tBank);
      LCD_PrintBCD2(tPatch);
      if (tPatch < 10)
      {
        lcd.setCursor(9, 0);
        LCD_PrintCString(F("0"));
      }
    }
    else {
      name_bank = uBank[device];
      name_patch = uPatch[device];
      LCD_PrintBCD1(uBank[device]);
      LCD_PrintBCD2(uPatch[device]);
      if (uPatch[device] < 10)
      {
        lcd.setCursor(9, 0);
        LCD_PrintCString(F("0"));
      }
      tBank = uBank[device];
      tPatch = uPatch[device];
    }

    show_rom_catalog_name =
        (matrix_model != MATRIX_6) && Matrix_IsRomBank(name_bank) && (Alt != 0);

    lcd.setCursor(11, 0);
    LCD_PrintCString(F(" "));
    if (show_rom_catalog_name
        || patch_show_browse_preview
        || !UI_Patch_RamSyncedWithDisplayedSlot()) {
      if (ui_patch_name_disp_bank != name_bank
          || ui_patch_name_disp_patch != name_patch) {
        ToneName_LoadForDisplay(name_bank, name_patch);
        ui_patch_name_disp_bank = name_bank;
        ui_patch_name_disp_patch = name_patch;
      }
      for (nameIndex = 0; nameIndex < 8; nameIndex++)
        LCD_PrintChar(ToneName[nameIndex]);
    }
    else {
      for (nameIndex = 0; nameIndex < 8; nameIndex++) {
        unsigned char patch_char = EditBuffer[device][nameIndex];
        if (patch_char < 0x20) /* Matrix 1000 patch name encoding */
          patch_char += 0x40;
        LCD_PrintChar(patch_char);
      }
    }
  }
}

/////////////////////////////////////////////////////////////////////////////
//  Display patch pages, page 1 for bank and program changes,
//  page 2 for MIDI channel setup, edit buffer init and patch compare//
// page3 for Bank dump from Matrix 1000
/////////////////////////////////////////////////////////////////////////////
void UI_Display_Patch (void)
{
  if (SoftPanel.Page != patch_scroll_poll_snap_page)
  {
    patch_scroll_poll_snap_page = SoftPanel.Page;
    patch_scroll_poll_window_end_ms = 0;
    patch_scroll_preview_end_ms = 0;
  }

  switch (SoftPanel.Page) {

    /*
      PATCH PAGE 1
      []  []   [ ]  []  []
      01234567890123456789
      Patch u0000 ________
      GET Init Org Edt SAV
    */
    case SOFT_PAGE1:
      DOUT_PinSet1(DIN_ConfigMap[DIN_PATCH].dout_pin);		// on
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin); 		// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_OSCILLATORS].dout_pin); // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_FILTER].dout_pin); 		// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_ENVELOPES].dout_pin); 	// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_KEYBOARD].dout_pin); 	// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX].dout_pin); 		// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_CFG].dout_pin);     // off

      UI_Patch_RedrawPage1Row0();

      if (!UI_TempMessageActive())
      {
        lcd.setCursor(0, 1);
        lcd.print(F("GET SND SBUF RST SAV"));
      }

      break;

    /*
      2nd page : Get whole bank from M1000 ?
      PATCH PAGE 2
      []  []   [ ]  []  []
      12345678901234567890
      mBank:_      uBank:_
      d  u     GET   d  u
      *  *      o    *  *
    */
    case SOFT_PAGE2:
      DOUT_PinSet1(DIN_ConfigMap[DIN_PATCH].dout_pin);		// on
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin); 		// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_OSCILLATORS].dout_pin); // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_FILTER].dout_pin); 		// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_ENVELOPES].dout_pin); 	// off (no guidance LEDs)
      DOUT_PinSet0(DIN_ConfigMap[DIN_KEYBOARD].dout_pin); 	// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX].dout_pin); 		// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_CFG].dout_pin);     // off

      //1st line
      LCD_Clear();
      lcd.setCursor(0, 0);
      LCD_PrintCString(F("mBank:"));
      LCD_PrintBCD1(BankNumberDump);
      lcd.setCursor(8, 0);
      lcd.write(255); lcd.write(255); lcd.write((byte)0); //LCD_PrintCString(F("==>"));
      lcd.setCursor(12, 0);
      LCD_PrintCString(F(" Bank"));
      LCD_PrintBCD2(uBank[device]);
      //2nd line
      lcd.setCursor(0, 1);
      lcd.write((byte)6); //LCD_PrintChar(CHAR_DOWN);
      lcd.setCursor(4, 1);
      lcd.write((byte)7); //LCD_PrintChar(CHAR_UP);
      lcd.setCursor(10, 1);
      LCD_PrintCString(F("GET "));	//68
      lcd.setCursor(16, 1);
      lcd.write((byte)6); //LCD_PrintChar(CHAR_DOWN);
      lcd.setCursor(19, 1);
      lcd.write((byte)7); //LCD_PrintChar(CHAR_UP);


      if (MIDI_ReceivingBank)
      {
        lcd.setCursor(0, 1);
        lcd.print(F("Getting MTRX Bank "));
        LCD_PrintBCD1(BankNumberDump);
        lcd.print(F(" "));
      }
      break;

    /*
      3rd page : Get patch from M1000 and save to BS ?
      PATCH PAGE 4
      []  []   [ ]  []  []
      12345678901234567890
      m000 ________ u000
      d  u   SAVE  d   u
      *  *     o    *  *
    */
    case SOFT_PAGE3:
    {
      unsigned char j;

      DOUT_PinSet1(DIN_ConfigMap[DIN_PATCH].dout_pin);		// on
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin); 		// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_OSCILLATORS].dout_pin); // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_FILTER].dout_pin); 		// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_ENVELOPES].dout_pin); 	// off (no guidance LEDs)
      DOUT_PinSet0(DIN_ConfigMap[DIN_KEYBOARD].dout_pin); 	// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX].dout_pin); 		// off
      DOUT_PinSet0(DIN_ConfigMap[DIN_CFG].dout_pin);     // off

      //1st line
      LCD_Clear();
      // patch number of M1000 :
      lcd.setCursor(1 , 0);
      LCD_PrintCString(F("m"));
      LCD_PrintBCD1(BankNumber);
      LCD_PrintBCD2(ProgramNumber);
      if (ProgramNumber < 10) {
        lcd.setCursor(3 , 0);
        LCD_PrintCString(F("0"));
      } // place a zero here for values below 10

      // name of patch :
      lcd.setCursor(6 , 0);
      for (j = 0; j < 8; j++) {
        unsigned char patch_char = EditBufferOrig[j];
        if (patch_char < 0x20) { // cf ASCII tables
          patch_char += 0x40; // +64 (0x40) compatible with Matrix 1000 patch names
        }
        LCD_PrintChar(patch_char);
      }
      // storage destination :
      lcd.setCursor(15 , 0);
      LCD_PrintBCD1(uBank[device]);
      LCD_PrintBCD2(uPatch[device]);
      if (uPatch[device] < 10) { // Patch
        lcd.setCursor(16, 0);
        LCD_PrintCString(F("0"));
      }

      //2nd line
      lcd.setCursor(1, 1);
      lcd.write((byte)6); //LCD_PrintChar(CHAR_DOWN);
      lcd.setCursor(5, 1);
      lcd.write((byte)7); //LCD_PrintChar(CHAR_UP);
      lcd.setCursor(8, 1);
      LCD_PrintCString(F("SAVE"));
      lcd.setCursor(14, 1);
      lcd.write((byte)6); //LCD_PrintChar(CHAR_DOWN);
      lcd.setCursor(18, 1);
      lcd.write((byte)7); //LCD_PrintChar(CHAR_UP);
      break;
    }

    /*
      PATCH PAGE 4
      []  []   [ ]  []  []
      12345678901234567890
      Copy&Paste EB/AP/SEQ
      CPY PAST EDT ARP SEQ
    */
    case SOFT_PAGE4:
      DOUT_PinSet1(DIN_ConfigMap[DIN_PATCH].dout_pin);    // on
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);     // off

      LCD_Clear();
      lcd.setCursor(0, 0);
      lcd.print(F("COPY & PASTE :      "));
      lcd.setCursor(0, 1);
      lcd.print(F("Cpy|Pst> Edt Arp Seq"));
      LED_SetWriteLayer(LED_LAYER_TOGGLE);
      DOUT_PinSet(DIN_ConfigMap[DIN_OSCILLATORS].dout_pin, copy);
      DOUT_PinSet(DIN_ConfigMap[DIN_FILTER].dout_pin, paste);
      LED_SetWriteLayer(LED_LAYER_SELECTION);
      break;

  }
}

void UI_Patch_PollScrollPreview(void)
{
  static bool was_scroll_preview_active;

  if (SoftPanel.Mode != Patch || SoftPanel.Page != SOFT_PAGE1)
  {
    patch_scroll_poll_window_end_ms = 0;
    patch_scroll_preview_end_ms = 0;
    was_scroll_preview_active = false;
    return;
  }
  bool scroll_preview_active = UI_Patch_ScrollPreviewActive();
  if (was_scroll_preview_active && !scroll_preview_active)
  {
    ui_patch_name_disp_bank = 255;
    ui_patch_name_disp_patch = 255;
    UI_Patch_RedrawPage1Row0();
  }
  was_scroll_preview_active = scroll_preview_active;

  unsigned long now = millis();
  if (now >= patch_scroll_poll_window_end_ms)
    return;
  static unsigned long last_poll_ms;
  if ((unsigned long)(now - last_poll_ms) < PATCH_SCROLL_POLL_INTERVAL_MS)
    return;
  last_poll_ms = now;

  if (!scroll_preview_active)
    return;

  if (!UI_TempMessageActive())
    SoftPanel_DisplayHandler();
  else
    UI_Patch_RedrawPage1Row0();
}

/////////////////////////////////////////////////////////////////////////////
//  Send MIDI for the patch pages, display patch name
/////////////////////////////////////////////////////////////////////////////
void UI_Handle_Patch(void)
{
  //	ChooseEditBuffer[device]ABCD(); // define which EditBuffer[device] to use

  if (SoftPanel.Page == SOFT_PAGE1) /////////////////////////////////////////////////// 1 ////////////////// PAGE 1
  {
    // encoder
    //    if (Shift) {
    //      uBank[device] += SoftPanel.EncoderValue;
    //    } else {
    //      uPatch[device] += SoftPanel.EncoderValue;
    //    }
    //
    //
    //    if (uPatch[device] > 200)
    //    {
    //      uPatch[device] = uPATCH_MAX;
    //      uBank[device]--;
    //    }
    //
    //    if (uPatch[device] > uPATCH_MAX)
    //    {
    //      uPatch[device] = 0;
    //      uBank[device]++;
    //    }
    //
    //    if (uBank[device] > 200)
    //    {
    //      uBank[device] = uBANK_MAX;
    //    }
    //
    //    if (uBank[device] > uBANK_MAX) {
    //      uBank[device] = 0;
    //    }
    MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
    if (Shift) {
      tBank += SoftPanel.EncoderValue;
    } else {
      tPatch += SoftPanel.EncoderValue;
    }


    if (tPatch > 200)
    {
      tPatch = uPATCH_MAX;
      tBank--;
    }

    if (tPatch > uPATCH_MAX)
    {
      tPatch = 0;
      tBank++;
    }

    if (tBank > 200)
    {
      tBank = uBANK_MAX;
    }

    if (tBank > uBANK_MAX) {
      tBank = 0;
    }

#if DEBUG_softpanel
    Serial.print(F("uPatch = ")); Serial.println(uPatch[device]);
#endif

    elapsedTime = 0; // for temporary msg
    if (SoftPanel.EncoderValue != 0)
    {
      unsigned long t = millis();
      patch_scroll_preview_end_ms = t + PATCH_SCROLL_PREVIEW_MS;
      patch_scroll_poll_window_end_ms = t + PATCH_SCROLL_PREVIEW_MS + PATCH_SCROLL_POLL_TAIL_MS;
      ui_patch_name_disp_bank = 255;
      ui_patch_name_disp_patch = 255;
    }
    if (UI_TempMessageActive())
      UI_Patch_RedrawPage1Row0();
    else
      UI_Display_Patch(); // row 0: browse slot + name; no EditBuffer load until ENC click


    // functions available on page 1 :
    switch (SoftPanel.Button) {
      case SOFT_EDIT_F1:
        if (Shift)
          UI_Arp_ShiftF1Hold();
        else
          UI_Arp_ToggleArpRouting();
        break;

      case SOFT_EDIT_F2:
        if (Shift)
          UI_Arp_ShiftF2Latch();
        else
          UI_Arp_ToggleSeqPlay();
        break;

      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE2; // go to next page
        break;

      case SOFT_EDIT_5: // SAV
        MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
        lcd.setCursor(0, 0);
        lcd.print(F("EditBuffer, Unison, "));
        lcd.setCursor(0, 1);
        lcd.print(F("Arp & Seq saved !   "));
        elapsedTime = 0; // keep full temporary-message duration

        ArpParameters_Store(device); // copy the ui_ in buffer[device] done in WritePatchtoBS() below
        Write_Patch_To_BS(device, uBank[device], uPatch[device]); // save patch buffer in BS
        Store_LastBankPatch_to_EEPROM(device, uBank[device], uPatch[device]); // save device & patch numbers in eeprom
        //Read_Patch_From_BS(device, uBank[device], uPatch[device]); // reload what's just been saved
        UI_Patch_MarkRamSyncedWithDisplayedSlot(device);
        UpdateDinStates(); // update LEDs
        // send EditBuffer[device] to core out for copy/past in MidiMonitor.app if necessary
        SendEditBuffer(device, INTERFACE_SERIAL3);
        MIDI_Send_UNISONDETUNE(INTERFACE_SERIAL, UnisonDetune[device]);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: // RST (init patch in EditBuffer); Shift+RST runs wizard instead
        MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
        if (Shift)
          WizardEditBuffer(device, 6);
        else
          InitEditBuffer();
        /* Show patch name from EditBuffer after reset/wizard; keep sync valid so display reads RAM. */
        UI_Patch_MarkRamSyncedWithDisplayedSlot(device);
        ARP_GLOBAL_INIT(device);
        if (localControl)
        {
          SendEditBuffer(device, INTERFACE_SERIAL);
          MIDI_Send_UNISONDETUNE(INTERFACE_SERIAL, 0);
        }
        SendEditBuffer(device, INTERFACE_SERIAL3);
        UpdateDinStates();
        MIDI_Send_UNISONDETUNE(INTERFACE_SERIAL3, 0);
        SoftPanel_DisplayHandler();
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: // SBUF (send current edit buffer)
        MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
        if (localControl)
        {
          SendEditBuffer(device, INTERFACE_SERIAL);
          MIDI_Send_UNISONDETUNE(INTERFACE_SERIAL, UnisonDetune[device]);
        }
        SendEditBuffer(device, INTERFACE_SERIAL3);
        UpdateDinStates();
        MIDI_Send_UNISONDETUNE(INTERFACE_SERIAL3, UnisonDetune[device]);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: // SND (send selected Ctrlr patch slot)
        MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
        Read_Patch_From_BS(device, uBank[device], uPatch[device]);
        UI_Patch_MarkRamSyncedWithDisplayedSlot(device);
        UpdateDinStates();
        if (localControl)
        {
          SendEditBuffer(device, INTERFACE_SERIAL);
          MIDI_Send_UNISONDETUNE(INTERFACE_SERIAL, UnisonDetune[device]);
        }
        SendEditBuffer(device, INTERFACE_SERIAL3);
        MIDI_Send_UNISONDETUNE(INTERFACE_SERIAL3, UnisonDetune[device]);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_1: // request current Matrix edit buffer only (no bank/program selection)
        if (!Device_MatrixPortHasMidiIn(device))
        {
          LCD_PrintTempRow(1, F("GET needs Matrix A IN"));
          elapsedTime = 0;
          SoftPanel_AckSoftKeyActivity();
          break;
        }
        if (Device_MatrixIs6(device))
          MIDI_EnterRemoteEditMode(INTERFACE_SERIAL);
        MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_TRANSIENT);
        MIDI_RequestCurrentEditBuffer(device, INTERFACE_SERIAL);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_INC: // increment 000-->001  099-->100 :: OK :)
        MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
        uPatch[device]++;
        uPatch[device] = uPatch[device] + Shift ;
        if (uPatch[device] > uPATCH_MAX) {
          uPatch[device] = 0;
          uBank[device]++;
          if (uBank[device] > uBANK_MAX)
            uBank[device] = 0;
        }
        tBank = uBank[device];
        tPatch = uPatch[device];
        patch_scroll_preview_end_ms = 0;
        patch_scroll_poll_window_end_ms = 0;

        UI_Patch_SendSelectedToMatrix(uBank[device], uPatch[device]);
        UI_Patch_InvalidateRamSlotSync(device);
        Read_Patch_From_BS(device, tBank, tPatch);
        UI_Arp_ResetRuntime();
        ArpParameters_Load(device);
        UI_Patch_MirrorPatchNavToCore(uBank[device], uPatch[device]);
        UI_Display_Patch();

        break;

      case SOFT_EDIT_DEC: // decrement 000-->3199 100-->099 :: OK :)
        MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
        uPatch[device]--;
        uPatch[device] = uPatch[device] - Shift ;
        if (uPatch[device] == 255) {
          uPatch[device] = uPATCH_MAX;
          uBank[device]--;
          if (uBank[device] == 255)
            uBank[device] = uBANK_MAX;
        }
        tBank = uBank[device];
        tPatch = uPatch[device];
        patch_scroll_preview_end_ms = 0;
        patch_scroll_poll_window_end_ms = 0;
        UI_Patch_SendSelectedToMatrix(uBank[device], uPatch[device]);
        UI_Patch_InvalidateRamSlotSync(device);
        Read_Patch_From_BS(device, tBank, tPatch);
        UI_Arp_ResetRuntime();
        ArpParameters_Load(device);
        UI_Patch_MirrorPatchNavToCore(uBank[device], uPatch[device]);
        UI_Display_Patch();

        break;

      case DIN_SHIFT:
        // nope
        break;

      case SOFT_EDIT_ENC_CLIC: // encoder click: load browsed slot into RAM + Matrix program
#if DEBUG_encoder
        Serial.println(F("SOFT_EDIT_ENC_CLIC load patch"));
#endif
        MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
        {
          unsigned char ub_prev = uBank[device];
          unsigned char up_prev = uPatch[device];
          if (tBank != uBank[device] || tPatch != uPatch[device]) {
            uBank[device] = tBank;
            uPatch[device] = tPatch;
          } else {
            tBank = uBank[device];
            tPatch = uPatch[device];
          }
          patch_scroll_preview_end_ms = 0;
          patch_scroll_poll_window_end_ms = 0;
          UI_Patch_SendSelectedToMatrix(uBank[device], uPatch[device]);
          if (uBank[device] != ub_prev || uPatch[device] != up_prev)
            UI_Patch_InvalidateRamSlotSync(device);
        }
        Read_Patch_From_BS(device, uBank[device], uPatch[device]);
        UI_Arp_ResetRuntime();
        ArpParameters_Load(device);
        UI_Patch_MarkRamSyncedWithDisplayedSlot(device);
        ui_patch_name_disp_bank = 255;
        ui_patch_name_disp_patch = 255;
        UI_Display_Patch();
        UI_Patch_MirrorPatchNavToCore(uBank[device], uPatch[device]);
        SoftPanel_AckSoftKeyActivity();
        break;
    }

  } // end of page 1

  else if (SoftPanel.Page == SOFT_PAGE2) //////////////////////////////////////////////// PAGE 2 ///////////////////////////
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        MIDI_ReceivingBank = false;
        SoftPanel.Page = SOFT_PAGE3; // goto page 3
        break;

      case SOFT_EDIT_1: // bank decrement
        BankNumberDump--;
        if (BankNumberDump == 255)
          BankNumberDump = 9;
        MIDI_SetBank(INTERFACE_SERIAL, BankNumberDump);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: // bank increment
        BankNumberDump++;
        if (BankNumberDump > 9)
          BankNumberDump = 0;
        MIDI_SetBank(INTERFACE_SERIAL, BankNumberDump);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: // click this button to store mBank into uBS
        // tell system we will receive a bank:
        MIDI_ReceivingBank = true; // toggle state
        MIDI_SetBank(INTERFACE_SERIAL, BankNumberDump);
        MIDI_BankRequest(INTERFACE_SERIAL, BankNumberDump);
        SoftPanel_AckSoftKeyActivity();
        // then store is done automatically in router.ino Handle(sysex)
        break;

      case SOFT_EDIT_4: // decrement BS
        if (uBank[device] == 0)
          uBank[device] = uBANK_MAX;
        else
          uBank[device]--;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5: // increment BS
        uBank[device]++;
        if (uBank[device] > uBANK_MAX)
          uBank[device] = 0;
        SoftPanel_AckSoftKeyActivity();
        break;
    }
  }
  else if (SoftPanel.Page == SOFT_PAGE3) // it's page 3  //////////////////////////////////////////////// PAGE 3 ////////////////////////////////////
  {
    switch (SoftPanel.Button) {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE4; // goto page 4
        break;

      case SOFT_EDIT_1: // decrement patch & bank
        ProgramNumber--;
        if (ProgramNumber == 255)
        {
          ProgramNumber = uPATCH_MAX;
          BankNumber--;
        }
        if (BankNumber == 255)
        {
          BankNumber = uBANK_MAX;
        }
        if (matrix_model == MATRIX_6)
        { // and ask corresponding Matrix patch using a SysEx msg
          MIDI_SendPatchProgram(INTERFACE_SERIAL, ProgramNumber);
          MIDI_RequestSinglePatch(INTERFACE_SERIAL, ProgramNumber);
        }
        else
        {
          // and ask corresponding Matrix patch using a SysEx msg
          MIDI_SetBank(INTERFACE_SERIAL, BankNumber);
          MIDI_RequestSinglePatch(INTERFACE_SERIAL, ProgramNumber);

        }
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: // increment patch & bank
        ProgramNumber++;
        if (ProgramNumber > uPATCH_MAX) {
          ProgramNumber = 0;
          BankNumber++;
        }
        if (BankNumber > uBANK_MAX) {
          BankNumber = 0;
        }
        if (matrix_model == MATRIX_6) {
          MIDI_SendPatchProgram(INTERFACE_SERIAL, ProgramNumber);
          MIDI_RequestSinglePatch(INTERFACE_SERIAL, ProgramNumber);
        }
        else
        {
          MIDI_SetBank(INTERFACE_SERIAL, BankNumber);
          MIDI_RequestSinglePatch(INTERFACE_SERIAL, ProgramNumber); // 0.99 works very well, do not change
        }
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: // click this button to store a patch sent by the Matrix1000 in the Ctrlr memory :
        // set arp, uni & seq to default
        Set_OrigArpUniSeq_toDefault();
        // then save
        Write_Patch_To_BS(device, uBank[device], uPatch[device]);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: // decrement BP
        uPatch[device]--;
        if (uPatch[device] == 255) {
          uPatch[device] = uPATCH_MAX;
          uBank[device]--;
        }
        if (uBank[device] == 255) {
          uBank[device] = uBANK_MAX;
        }

        if (uBank[device] > uBANK_MAX) {
          uBank[device] = 0;
        }
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5: // increment BP
        uPatch[device]++;
        if (uPatch[device] > uPATCH_MAX) {
          uPatch[device] = 0;
          uBank[device]++;
        }
        if (uBank[device] == 255) {
          uBank[device] = uBANK_MAX;
        }

        if (uBank[device] > uBANK_MAX) {
          uBank[device] = 0;
        }
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_ENC_CLIC: // encoder clic : load patch
        if (matrix_model == MATRIX_6)
        { // and ask corresponding Matrix patch using a SysEx msg
          MIDI_SendPatchProgram(INTERFACE_SERIAL, ProgramNumber);
          MIDI_RequestSinglePatch(INTERFACE_SERIAL, ProgramNumber);
        }
        else
        {
          // and ask corresponding Matrix patch using a SysEx msg
          MIDI_SetBank(INTERFACE_SERIAL, BankNumber);
          MIDI_RequestSinglePatch(INTERFACE_SERIAL, ProgramNumber);
        }
        break;

      default: break;
    }

    // encoder
    if (Shift)
    {
      uPatch[device] += SoftPanel.EncoderValue;
      if (uPatch[device] > uPATCH_MAX) {
        uPatch[device] = 0;
        uBank[device]++;
      }

      if (uPatch[device] == 255) {
        uPatch[device] = uPATCH_MAX;
        uBank[device]--;
      }

      if (uBank[device] == 255) {
        uBank[device] = uBANK_MAX;
      }

      if (uBank[device] > uBANK_MAX) {
        uBank[device] = 0;
      }
    }
    else
    {
      ProgramNumber += SoftPanel.EncoderValue;
      if (ProgramNumber > uPATCH_MAX) {
        ProgramNumber = 0;
        BankNumber++;
      }
      if (BankNumber > uBANK_MAX) {
        BankNumber = 0;
      }

      if (ProgramNumber == 255)
      {
        ProgramNumber = uPATCH_MAX;
        BankNumber--;
      }
      if (BankNumber == 255)
      {
        BankNumber = uBANK_MAX;
      }
    }
  } // end of page3
  else if (SoftPanel.Page == SOFT_PAGE4) ////////////////////////////////////////// PAGE 4 (copy/paste) ////////////
  {
    switch (SoftPanel.Button) {
      case DIN_PAGE:
        break;

      case SOFT_EDIT_1: // cpy
        copy = true;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: // past
        paste = true;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: // EditBuffer copying
        if (copy)        // copying
        {
          for (unsigned char i = 0; i < 134; i++)
          {
            copyBuffer[i] = EditBuffer[device][i]; // patch
          }
          copyBuffer[134] = UnisonDetune[device]; // unison
          copyBuffer[135] = 1; // typ EB
          copy = false;
          SoftPanel_AckSoftKeyActivity();
        }

        if (paste && UI_Patch_PasteGuard(1))        //pasting
        {
          for (unsigned char i = 0; i < 134; i++)
          {
            EditBuffer[device][i] = copyBuffer[i];
          }
          UnisonDetune[device] = copyBuffer[134];
          paste = false;
          SoftPanel_AckSoftKeyActivity();
        }
        else
          return; // quit

        break;

      case SOFT_EDIT_4:
        if (copy)        // copying
        {
          for (unsigned char i = 0; i < 20; i++)
          {
            copyBuffer[i] = ArpParameters[device][i];
          }
          copyBuffer[135] = 2; // typ ArpParam
          copy = false;
          SoftPanel_AckSoftKeyActivity();
        }

        if (paste && UI_Patch_PasteGuard(2))        //pasting
        {
          for (unsigned char i = 0; i < 20; i++)
          {
            ArpParameters[device][i] = copyBuffer[i];
          }
          paste = false;
          SoftPanel_AckSoftKeyActivity();
        }
        else return;
        break;

      case SOFT_EDIT_5:
        if (copy)        // copying
        {
          for (unsigned char i = 0; i < 32; i++)
          {
            for (unsigned char j = 0; j < 2; j++)
            {
              copyBuffer[2 * i + j] = sequence[i][j];
            }
          }
          copyBuffer[135] = 3;
          copy = false;
          SoftPanel_AckSoftKeyActivity();
        }

        if (paste && UI_Patch_PasteGuard(3))        //pasting
        {
          for (unsigned char i = 0; i < 32; i++)
          {
            for (unsigned char j = 0; j < 2; j++)
            {
              sequence[i][j] = copyBuffer[2 * i + j];
            }
          }
          paste = false;
          SoftPanel_AckSoftKeyActivity();
        }
        else return;
        break;

      default:
        break;

    }
  }
}//end of UI_Handle_Patch()

void UI_Patch_RefreshDisplayName(void)
{
  ui_patch_name_disp_bank = 255;
  ui_patch_name_disp_patch = 255;

  if (SoftPanel.Mode != Patch)
    return;

  if (UI_Patch_ScrollPreviewActive())
    ToneName_LoadForDisplay(tBank, tPatch);
  else
    ToneName_LoadForDisplay(uBank[device], uPatch[device]);
}
