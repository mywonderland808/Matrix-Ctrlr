#include "softpanel.h"
#include "livepanel.h"
#include "memo.h"
#include "oner.h"
#include "ui_patch.h"
#include "ui_arp.h"
#include "arp.h"
#include "define.h"
#include "din.h"
#include "matrix_masters.h"
#include "chords.h"
#include "arpseq_presets.h"
#include "swing.h"

///////////////////////////////////////////////////////////
// Boot sequence
///////////////////////////////////////////////////////////
void Boot(void)
{
  booting = 1;

  delay(200);
  Serial.print(F("Matrix Ctrlr v")); Serial.println(firmware);
  Serial.println(F("Boot() "));

  ReadDigital_BootStabilize();

  /* Virgin int EEPROM before TestMode or normal boot (TestMode blocks the rest of Boot()). */
  if (IntEepromNeedsFactoryInit())
    FORMAT_Memory(4);

  if (DIN_TestModeKeysHeld())
    TestMode();

  for (unsigned char i = 0; i < NBR_LED; ++i)
  {
    SR.Led_Pin_Write(i, 1);
    delay(10);
    SR.Led_Pin_Write(i, 0);
  }

  // show firmware version on display
  Display_FW(); delay(500);

  lcd.setCursor(0, 0);
  lcd.print(F("--- Boot  System ---"));

  MatrixMasters_BootInit();

  // automatically reboot if Formatting necessary

  /////////////////////// recall system config ////////////////////////
  Serial.println(F("recall system config"));

  lcd.setCursor(0, 1);
  lcd.print(F("recall system config"));

  // stabilise analog inputs, but first check for a working JTR value
  ADC_LoadFilterRatioFromEeprom();

  // recall interface behaviour:
  encoder_inverted = EEPROM.read(EEPROM_ENCODER_INVERTED);  // read encoder config
  mThru_XCc = EEPROM.read(EEPROM_MTHRU_XCC);
  systmClock = EEPROM.read(EEPROM_SYS_CLK);
  localControl = EEPROM.read(EEPROM_LOCAL_CONTROL);
  unsigned char coreMirrorFlagsFromEeprom = EEPROM.read(EEPROM_CORE_MIRROR);
  if (EEPROM.read(EEPROM_CORE_MIRROR_MARKER) != CORE_MIRROR_EEPROM_MARKER)
  {
    coreMirrorFlagsFromEeprom = CORE_MIRROR_INCOMING_CC | CORE_MIRROR_PATCH_NAV;
    EEPROM.update(EEPROM_CORE_MIRROR, coreMirrorFlagsFromEeprom);
    EEPROM.update(EEPROM_CORE_MIRROR_MARKER, CORE_MIRROR_EEPROM_MARKER);
  }
  coreMirrorFlagsFromEeprom &= CORE_MIRROR_ALL;
  coreMirrorFlags = coreMirrorFlagsFromEeprom;
  /* N2D (arp+seq notes to Core OUT) is a global mirror bit; keep the runtime bool the arp/seq engines
     read in sync. Units whose stored flags predate this bit read bit2 = 0, i.e. N2D defaults OFF. */
  arp_send_notes = (coreMirrorFlags & CORE_MIRROR_ARPSEQ_NOTES) != 0;

  delayMicroseconds (50);
  for (unsigned char k = 0; k < 128; k++)
    ReadAnalog();
  ReadDigital_BootStabilize();

  // Ext bankstick auto-FORMAT disabled on boot (case 3 wipes mem_0/mem_2 after hostlink).
  // Use CFG Shift+Bnk or USB hostlink import instead.

  // recall base MIDI channel and thru library settings
  MIDI_Init();

  if (MIDITHRU_OFF_BOOT)
  {
    MIDI3.turnThruOff(); // disable MIDI Thru on CORE OUT
    MIDI1.turnThruOff(); // disable MIDI Thru on Matrix A
  }
  delay(300);
  /* M1000 masters: EEPROM @500 loaded in MatrixMasters_BootInit(); no SysEx OUT at boot. */

  // finally turn off LEDs
  for (unsigned char i = 0; i < NBR_LED; ++i)
    SR.Led_Pin_Write(i, 0);

  // load softpanel (default display)
  //SoftPanel_Init();

  //  recall Zone[] definition
  // ZONE_Init();
  ZONE_Load();

  /////////////////////// recall patch config ////////////////////////
  /*
    Boot patch recall — keep this block in sync if Device_Init, PATCH_RecallSlot, or the
    sequence below changes (see docs/REGRESSION_CHECKLIST.md §8, “Boot recall documentation”).

    1) Read which synth type is on each MIDI port (Matrix-1000 vs Matrix-6) from EEPROM.

    2) For devices A through D:
       - Pick the UART and model for that port; Matrix-6 ports enter remote edit mode.
       - Restore last bank/program numbers from internal EEPROM only (no bankstick read).

    3) Select last session device (EEPROM_DEVICE); read that slot from bankstick into
       EditBuffer + arp/seq. Other ports load from bankstick on Device_Select only.
       Do not push the patch to the synth on boot; use SND or the DAW when needed.

    4) Send all-notes-off on every Matrix port, align the patch browser with the loaded
       slot, then bring up the soft panel and front-panel LEDs.
  */
  Serial.println(F("recall patch config"));

  lcd.setCursor(0, 1);
  lcd.print(F("recall patch config "));

  ReadDigital_BootStabilize();
  if (DIN_TestModeKeysHeld())
    TestMode();

  Matrix_Model_Init();

  unsigned char bootDevice = EEPROM.read(EEPROM_DEVICE);
  if (!Memo_DeviceIndexValid(bootDevice))
    bootDevice = MATRIX_DEVICE_A;

  for (unsigned char d = MATRIX_DEVICE_A; d <= MATRIX_DEVICE_D; d++) {
    Device_Init(d);
    PATCH_RecallSlot(d);
    if (d != bootDevice)
      UI_Patch_InvalidateRamSlotSync(d);
  }

  device = bootDevice;
#if DEBUG_device
  Serial.print(F("Boot() / device = ")); Serial.println(device, DEC);
#endif

  Device_Init(device);
  Read_Patch_From_BS(device, uBank[device], uPatch[device]);
  UI_Patch_MarkRamSyncedWithDisplayedSlot(device);
  UI_Arp_ResetRuntime();
  ARP_ResetChordStack();
  /* ARP/SEQ are global presets, not per-patch: recall the last-used ARP+SEQ preset. */
  ArpSeqPreset_BootRecall();
  /* Point the ARP hub selection at the recalled slots so the displayed number matches live state
     (otherwise the hub shows slot 1 while activation plays the last-used slot). */
  UI_Arp_SyncPresetSelToLastUsed();
  initChords();
  Swing_Init();
  ChordEeprom_Load();
  delay(200);

  /////////////////////// recall silent notes ////////////////////////
  Serial.println(F("recall silent notes"));

  lcd.setCursor(0, 1);
  lcd.print(F("-- all notes off --"));

  // all notes off for Devices
  MIDI1.sendControlChange(123, 0, MIDI_CHANNEL);
  MIDI2.sendControlChange(123, 0, MIDI_CHANNEL + 1);
#if SOFTSERIAL_ENABLED
  MIDI4.sendControlChange(123, 0, MIDI_CHANNEL + 2);
  MIDI5.sendControlChange(123, 0, MIDI_CHANNEL + 3);
#endif

  delay(200);

  /* tBank/tPatch default to 0; align browse cursor with the patch loaded from bankstick. */
  UI_Patch_SyncScrollSlotsFromLoaded();

  LCD_Clear();
  SoftPanel_Init();
  UpdateDinStates();

  UI_BootUiArmSettleTimer();
  elapsedTime = ELAPSED_TEMP_MESSAGE_EXPIRED_MS;

  send_start = send_tick = true;

  Serial.println(F("End of Boot.")); Serial.println();

}
