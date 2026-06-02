#include "matrix_masters.h"
#include <avr/pgmspace.h>
#include <EEPROM.h>
#include "lcd.h"
#include "device.h"
#include "Midi.h"
#include "softpanel.h"
#include "ui_cfg.h"

unsigned char matrixMastersRam[MATRIX_MASTERS_SIZE];
bool matrixMastersValid;
bool matrixMastersCapturePending;
bool matrixMastersDawProxyPending;

static unsigned long matrixMastersCaptureStartedMs;

// factory DefaultMasterParameters [ ] captured from Matrix 1000 using serial debug :
// 0,40,0,0,0,0,1,63,0,0,63,0,1,1,1,1,0,4,64,1,2,0,0,27,0,0,0,1,5,0,0,1,0,0,0,0,255,255,...
const unsigned char defaultMatrixMasters[MATRIX_MASTERS_SIZE] PROGMEM =
{
  0, // not used [byte 0]
  48, // vibrato speed : 0 - 63
  0, // vibrato speed mod source code :  0ff, Lev2, Ped1
  0, // vibrato speed modulation amount : 0-63
  0, // vibrato waveform : tri, upsaw, dnsaw, squ, randm, noise
  0, // vibrato amplitude : 0 - 63
  1, // vibrato amp mode source code :  0ff, Lev2, Ped1
  63, // vibrato amp modulation amount : 0-63
  0, // Master tune (signed6) : -32 +32
  0, // not used
  0, // not used
  0, // MIDI basic channel : 0 - 15
  1, // MIDI OMNI mode : enabled = 1
  1, // MIDI controllers enabled : 0/1
  0, // MIDI patch change enabled : 0/1
  0, // not used
  0, // not used
  4, // MIDI Pedal1 controller (4 Foot) : 0-127
  64, // MIDI Pedal2 controller (64 sustain) : 0-127
  1, // MIDI Lever2 controller (1 Modwheel) : 0-127
  2, // MIDI Lever3 controller (2 Breath) : 0-127
  0, // not used [bytes 21 to 31]
  0, // not used
  0, // not used
  0, // not used
  0, // not used
  0, // not used
  0, // not used
  0, // not used
  0, // not used
  0, // not used
  0, // not used (byte31)
  0, // MIDI Echo Enabled : 0/1 (false/true)
  0, // not used (byte 33)
  0, // Master Transpose (signed7) : -63 +63 [byte 34]
  0, // MIDI Mono Mode enable : 0/1
  255, // Group enables [byte 36]
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255,
  255, // Group Enables end [byte 161]
  0, // not used [byte 162]
  0, // not used [byte 163]
  12, // Bend range in semi tones (1bit ?? user manual is false) : 0 - 24
  0, // Bank lock enable (in MSB Only)
  1, // Number of units (group mode) (1bit)
  0, // Current unit number (group mode) (1bit)
  0, // Group mode enable (in MSB only) (1bit)
  0, // Unison enable (1bit)
  0, // Volume invert enable (1bit)
  0, // Memory protect enable (1bit)
};

static unsigned char MatrixMasters_ReadByte(const unsigned char *source, bool fromProgmem, unsigned char index)
{
  if (fromProgmem)
    return pgm_read_byte_near(source + index);
  return source[index];
}

static void MatrixMasters_SendSysex(const unsigned char *source, bool fromProgmem, unsigned char interface,
                                    bool showStatusMessage)
{
  unsigned char checksum = 0;
  byte sysex[MATRIX_MASTERS_SYSEX_SIZE];

  if (showStatusMessage)
  {
    lcd.setCursor(0, 1);
    lcd.print(F("Dumping Master ...  "));
    elapsedTime = 0;
  }

  sysex[0] = 0xf0;
  sysex[1] = MATRIX_MASTERS_SYSEX_MFG;
  sysex[2] = MATRIX_MASTERS_SYSEX_DEVICE;
  sysex[3] = MATRIX_MASTERS_SYSEX_CMD;
  sysex[4] = MATRIX_MASTERS_SYSEX_VERSION;

  for (unsigned char byteIndex = 0; byteIndex < MATRIX_MASTERS_SIZE; byteIndex++)
  {
    unsigned char value = MatrixMasters_ReadByte(source, fromProgmem, byteIndex);
    sysex[MATRIX_MASTERS_SYSEX_HDR_LEN + 2 * byteIndex] = value & 0x0f;
    sysex[MATRIX_MASTERS_SYSEX_HDR_LEN + 2 * byteIndex + 1] = (value >> 4) & 0x0f;
    checksum += value;
  }

  sysex[MATRIX_MASTERS_SYSEX_CHK_IDX] = checksum & 0x7f;
  sysex[MATRIX_MASTERS_SYSEX_END_IDX] = 0xf7;

  switch (interface)
  {
    case INTERFACE_SERIAL1:
      MIDI1.sendSysEx(sizeof(sysex), sysex, true);
      break;

    case INTERFACE_SERIAL2:
      MIDI2.sendSysEx(sizeof(sysex), sysex, true);
      break;

    case INTERFACE_SERIAL3:
      {
        unsigned char clockStamp = systmClock;
        systmClock = MIDCLK;
        MIDI3.sendSysEx(sizeof(sysex), sysex, true);
        systmClock = clockStamp;
      }
      break;

#if SOFTSERIAL_ENABLED
    case INTERFACE_SERIAL4:
      MIDI4.sendSysEx(sizeof(sysex), sysex, true);
      break;

    case INTERFACE_SERIAL5:
      MIDI5.sendSysEx(sizeof(sysex), sysex, true);
      break;
#endif

    default:
      break;
  }
}

void MatrixMasters_BootInit(void)
{
  MatrixMasters_LoadFromEeprom();
  matrixMastersValid = false;
  matrixMastersCapturePending = false;
  matrixMastersDawProxyPending = false;
}

void MatrixMasters_InitFromDefaults(void)
{
  for (unsigned char byteIndex = 0; byteIndex < MATRIX_MASTERS_SIZE; byteIndex++)
    matrixMastersRam[byteIndex] = pgm_read_byte_near(&defaultMatrixMasters[byteIndex]);
}

void MatrixMasters_Invalidate(void)
{
  matrixMastersValid = false;
}

void MatrixMasters_LoadFromEeprom(void)
{
  for (unsigned char byteIndex = 0; byteIndex < MATRIX_MASTERS_SIZE; byteIndex++)
    matrixMastersRam[byteIndex] = EEPROM.read(EEPROM_MATRIX_MASTERS + byteIndex);
}

void MatrixMasters_StoreToEeprom(void)
{
  for (unsigned char byteIndex = 0; byteIndex < MATRIX_MASTERS_SIZE; byteIndex++)
    EEPROM.update(EEPROM_MATRIX_MASTERS + byteIndex, matrixMastersRam[byteIndex]);
}

bool MatrixMasters_IsValid(void)
{
  return matrixMastersValid;
}

bool MatrixMasters_CanAccessMenu(void)
{
  return (matrix_model_A == MATRIX_1000);
}

bool MatrixMasters_ValidatePackedSysex(const byte *packedSysex)
{
  unsigned char checksum = 0;

  for (unsigned char byteIndex = 0; byteIndex < MATRIX_MASTERS_SIZE; byteIndex++)
  {
    unsigned char lowNibble = packedSysex[MATRIX_MASTERS_SYSEX_HDR_LEN + 2 * byteIndex] & 0x0f;
    unsigned char highNibble = packedSysex[MATRIX_MASTERS_SYSEX_HDR_LEN + 2 * byteIndex + 1] & 0x0f;
    checksum += (highNibble << 4) | lowNibble;
  }

  return (packedSysex[MATRIX_MASTERS_SYSEX_CHK_IDX] == (checksum & 0x7f));
}

static void MatrixMasters_UnpackPackedSysex(const byte *packedSysex)
{
  for (unsigned char byteIndex = 0; byteIndex < MATRIX_MASTERS_SIZE; byteIndex++)
  {
    unsigned char lowNibble = packedSysex[MATRIX_MASTERS_SYSEX_HDR_LEN + 2 * byteIndex] & 0x0f;
    unsigned char highNibble = packedSysex[MATRIX_MASTERS_SYSEX_HDR_LEN + 2 * byteIndex + 1] & 0x0f;
    matrixMastersRam[byteIndex] = (highNibble << 4) | lowNibble;
  }
}

bool MatrixMasters_TryImportPackedSysex(const byte *packedSysex)
{
  if (!MatrixMasters_ValidatePackedSysex(packedSysex))
    return false;

  MatrixMasters_UnpackPackedSysex(packedSysex);
  MatrixMasters_StoreToEeprom();
  matrixMastersValid = true;
  return true;
}

void MatrixMasters_CancelPending(void)
{
  matrixMastersCapturePending = false;
  matrixMastersDawProxyPending = false;
  UI_Cfg_DisarmDumpMst();
}

void MatrixMasters_SendToInterface(unsigned char interface)
{
#if DEBUG_master
  Serial.println(F("MatrixMasters_SendToInterface()"));
  Serial.print(F("interface = "));
  Serial.println(interface, HEX);
#endif
  MatrixMasters_SendSysex(matrixMastersRam, false, interface, true);
}

void MatrixMasters_SendFactoryDefaultsToInterface(unsigned char interface)
{
  MatrixMasters_SendSysex(defaultMatrixMasters, true, interface, true);
}

void MatrixMasters_OnImported(void)
{
  matrixMastersCapturePending = false;

  if (matrixMastersDawProxyPending)
  {
    matrixMastersDawProxyPending = false;
    MatrixMasters_SendToInterface(INTERFACE_SERIAL3);
  }
}

bool MatrixMasters_TryEnterFromCfgHub(void)
{
  if (!MatrixMasters_CanAccessMenu())
  {
    lcd.setCursor(0, 1);
    lcd.print(F("No M1000 on port A "));
    elapsedTime = 0;
    return false;
  }

  if (!matrixMastersValid)
    MatrixMasters_RequestCaptureOnPortA();

  return true;
}

void MatrixMasters_RequestCaptureOnPortA(void)
{
  if (!MatrixMasters_CanAccessMenu())
    return;

  matrixMastersCapturePending = true;
  matrixMastersCaptureStartedMs = millis();
  lcd.setCursor(0, 1);
  lcd.print(F("Reading masters...  "));
  elapsedTime = 0;
  MIDI_RequestMastersParameters(INTERFACE_SERIAL1);
}

void MatrixMasters_HandleDawRequest(void)
{
  if (!MatrixMasters_CanAccessMenu())
    return;

  matrixMastersDawProxyPending = true;
  MatrixMasters_RequestCaptureOnPortA();
}

void MatrixMasters_PollCapture(void)
{
  if (!matrixMastersCapturePending)
    return;

  if (matrixMastersValid)
  {
    matrixMastersCapturePending = false;
    return;
  }

  if ((millis() - matrixMastersCaptureStartedMs) > MATRIX_MASTERS_CAPTURE_TIMEOUT_MS)
  {
    MatrixMasters_CancelPending();
    if (SoftPanel.Mode == Cfg)
    {
      lcd.setCursor(0, 1);
      lcd.print(F("No Masters received"));
      elapsedTime = 0;
    }
  }
}

void MatrixMasters_CommitEdits(bool showPortAStatus)
{
  if (!MatrixMasters_CanAccessMenu() || matrixMastersCapturePending)
    return;

  MatrixMasters_StoreToEeprom();
  MatrixMasters_SendSysex(matrixMastersRam, false, INTERFACE_SERIAL1, false);
  if (showPortAStatus)
  {
    lcd.setCursor(0, 1);
    lcd.print(F("Masters -> port A   "));
    elapsedTime = 0;
  }
}

void MatrixMasters_SendToPortA(void)
{
  MatrixMasters_SendToInterface(INTERFACE_SERIAL1);
}

static void MatrixMasters_SendToMatrixDevice(unsigned char matrixDevice, bool showStatusMessage)
{
  if (!Device_MatrixIs6(matrixDevice))
    MatrixMasters_SendSysex(matrixMastersRam, false, Device_MatrixUart(matrixDevice), showStatusMessage);
}

void MatrixMasters_SyncToAllMatrix1000Ports(void)
{
  if (!MatrixMasters_CanAccessMenu())
    return;

  MatrixMasters_SendToMatrixDevice(MATRIX_DEVICE_A, true);
  MatrixMasters_SendToMatrixDevice(MATRIX_DEVICE_B, false);
#if SOFTSERIAL_ENABLED
  MatrixMasters_SendToMatrixDevice(MATRIX_DEVICE_C, false);
  MatrixMasters_SendToMatrixDevice(MATRIX_DEVICE_D, false);
#endif
  lcd.setCursor(0, 1);
  lcd.print(F("Masters -> all 1K  "));
  elapsedTime = 0;
}

void MatrixMasters_ApplyTemplateToPortA(void)
{
  if (!MatrixMasters_CanAccessMenu())
    return;

  MatrixMasters_InitFromDefaults();
  MatrixMasters_StoreToEeprom();
  matrixMastersValid = false;
  MatrixMasters_SendSysex(defaultMatrixMasters, true, INTERFACE_SERIAL1, false);
  lcd.setCursor(0, 1);
  lcd.print(F("Masters -> port A   "));
  elapsedTime = 0;
}
