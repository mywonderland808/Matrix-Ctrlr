#include "softpanel.h"
#include "livepanel.h"
#include "memo.h"
#include "oner.h"
#include "ui_patch.h"
#include "ui_arp.h"
#include "define.h"


///////////////////////////////////////////////////////////
// Boot sequence
///////////////////////////////////////////////////////////
void Boot(void)
{
  booting = 1;

  delay(200);
  Serial.print(F("Matrix Ctrlr v")); Serial.println(firmware);
  Serial.println(F("Boot() "));

  for (unsigned char i = 0; i < NBR_LED; ++i)
  {
    SR.Led_Pin_Write(i, 0); // turn off all LEDs
    SR.Led_Pin_Write(i, 1); // allume d'abord toutes les LEDS
    delay(10);
  }

  // show firmware version on display
  Display_FW(); delay(500);

  lcd.setCursor(0, 0);
  lcd.print(F("--- Boot  System ---"));

  /////////////////////// check formatting ////////////////////////

  // check internal eeprom formated previously
  if ( Check_IntEEPROM_Format())
    FORMAT_Memory(4);

  // automatically reboot if Formatting necessary

  /////////////////////// recall system config ////////////////////////
  Serial.println(F("recall system config"));

  lcd.setCursor(0, 1);
  lcd.print(F("recall system config"));

  // stabilise analog inputs, but first check for a working JTR value
  filter_ratio = EEPROM.read(EEPROM_FILTER_RATIO);
  if (filter_ratio == 0 || filter_ratio > 9) {
    filter_ratio = 1;
    EEPROM.update(EEPROM_FILTER_RATIO, filter_ratio);
  }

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
  coreMirrorFlagsFromEeprom &= (CORE_MIRROR_INCOMING_CC | CORE_MIRROR_PATCH_NAV);
  coreMirrorFlags = coreMirrorFlagsFromEeprom;

  delayMicroseconds (50);
  for (unsigned char k = 0; k < 128; k++)
    ReadAnalog();
  for (unsigned char k = 0; k < 32; k++)
    ReadDigital();

  // check 24LC512 as blank or formatted before previously
  if (Check_ExtEEPROM_Format(0) || Check_ExtEEPROM_Format(2))
    FORMAT_Memory(3);

  // recall base midi channel and thru lib functionnality
  MIDI_Init();

  if (MIDITHRU_OFF_BOOT)
  {
    MIDI3.turnThruOff(); // disable MIDI Thru on CORE OUT
    MIDI1.turnThruOff(); // disable MIDI Thru on Matrix A
  }
  delay(300);
  // send global parameters to DAW
  SendGlobalParameters(INTERFACE_SERIAL3);

  // and to devices
  SendGlobalParameters(INTERFACE_SERIAL1);
  SendGlobalParameters(INTERFACE_SERIAL2);
  SendGlobalParameters(INTERFACE_SERIAL4);
  SendGlobalParameters(INTERFACE_SERIAL5);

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
    Boot patch recall — keep this block in sync if Device_Init, PATCH_Init, or the
    sequence below changes (see REGRESSION_CHECKLIST.md §8, “Boot recall documentation”).

    1) Read which synth type is on each MIDI port (Matrix-1000 vs Matrix-6) from EEPROM.

    2) For devices A through D:
       - Pick the UART and model for that port; Matrix-6 ports enter remote edit mode.
       - Restore last bank/program numbers from internal EEPROM.
       - Load that slot from the bankstick into controller RAM (EditBuffer + arp/seq).
       - Do not push the patch to the synth on boot; use SND or the DAW when you want
         the Matrix to match.

    3) Switch to whichever device was selected last session (EEPROM_DEVICE) and repeat
       the device/patch setup, then refresh ARP/SEQ state for that device.

    4) Send all-notes-off on every Matrix port, align the patch browser with the loaded
       slot, then bring up the soft panel and front-panel LEDs.
  */
  Serial.println(F("recall patch config"));

  lcd.setCursor(0, 1);
  lcd.print(F("recall patch config "));

  Matrix_Model_Init();

  for (unsigned char d = MATRIX_DEVICE_A; d <= MATRIX_DEVICE_D; d++) {
    Device_Init(d);
    PATCH_Init(d);
  }

  // Last device used before power-off:
  device = EEPROM.read(EEPROM_DEVICE);
#if DEBUG_device
  Serial.print(F("Boot() / device = ")); Serial.println(device, DEC);
#endif

  Device_Init(device);
  PATCH_Init(device);
  Read_Patch_From_BS(device, uBank[device], uPatch[device]);
  UI_Arp_ResetRuntime();
  ArpParameters_Load(device);
  ARP_ResetChordStack();
  initChords();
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

  // PUT THESE 3 lines in a function accessible from the ARP page to initialize ARP&SEQ: done above
  //  ArpParameters_Init(); // set default arp parameters
  //  ARP_ResetChordStack();
  //  Init_Seq();

  delay(200);

  // Match browse cursor to loaded patch (tBank/tPatch are otherwise 0 at cold boot → garbage "preview").
  UI_Patch_SyncScrollSlotsFromLoaded();

  // load softpanel (default display)
  SoftPanel_Init();
  UpdateDinStates();

  // ready to start :)
  send_start = send_tick = true;

  Serial.println(F("End of Boot.")); Serial.println();

}
