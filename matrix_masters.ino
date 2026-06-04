#include "matrix_masters.h"
#include <avr/pgmspace.h>
#include <EEPROM.h>
#include "lcd.h"
#include "device.h"
#include "Midi.h"
#include "softpanel.h"
#include "ui_cfg.h"
#include "Display.h"

unsigned char matrixMastersRam[MATRIX_MASTERS_SIZE];
bool matrixMastersValid;
bool matrixMastersCapturePending;
bool matrixMastersDawProxyPending;

static unsigned long matrixMastersCaptureStartedMs;
static bool matrixMastersHadValidBeforeCapture;
static bool matrixMastersEditsDirty;

// Factory default master block (M1000 serial capture):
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
  0, // Master tune (6-bit signed packed): 0 = in tune, ±31 fine steps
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
  0, // Master Transpose (6-bit signed packed): 0, ±24 semitones on M1000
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
  MATRIX_MASTERS_BEND_DEFAULT, // Bend range semitones (M1000 default 2; valid 1–24)
  0, // Bank lock enable (MSB only)
  1, // Group num units: 1 = off; 2..6 = group size (byte 166)
  0, // Group unit number: 0 = master; 1..15 on Ext Func 5 G00..G15 (byte 167)
  0, // Group mode enable (MSB only, byte 168)
  0, // Unison enable (1bit)
  0, // Volume invert enable (1bit)
  0, // Memory protect enable (1bit)
};

int MatrixMasters_Packed6ToSigned(unsigned char packedByte)
{
  if (packedByte == 0)
    return 0;
  if (packedByte <= 31)
    return (int)packedByte;
  return -(int)(packedByte & 0x1f);
}

unsigned char MatrixMasters_SignedToPacked6(int signedValue)
{
  if (signedValue == 0)
    return 0;
  if (signedValue > 0)
    return (unsigned char)signedValue;
  return (unsigned char)(32 + (-signedValue));
}

/* Wire byte 164: plain semitones 1–24; some units pad one nibble with 0xF (wire 0x2F → 2).
   0xFF (blank EEPROM) must not be treated as valid: both nibbles are 0xF → default. */
static unsigned char MatrixMasters_DecodeBendWireByte(unsigned char rawByte)
{
  if (rawByte >= MATRIX_MASTERS_BEND_MIN && rawByte <= MATRIX_MASTERS_BEND_MAX)
    return rawByte;

  unsigned char lowNibble = (unsigned char)(rawByte & 0x0f);
  unsigned char highNibble = (unsigned char)((rawByte >> 4) & 0x0f);

  if (lowNibble == 0x0f && highNibble == 0x0f)
    return MATRIX_MASTERS_BEND_DEFAULT;

  bool lowValid = (lowNibble >= MATRIX_MASTERS_BEND_MIN && lowNibble <= MATRIX_MASTERS_BEND_MAX);
  bool highValid = (highNibble >= MATRIX_MASTERS_BEND_MIN && highNibble <= MATRIX_MASTERS_BEND_MAX);

  if (lowNibble == 0x0f && highValid)
    return highNibble;
  if (highNibble == 0x0f && lowValid)
    return lowNibble;

  if (highValid && !lowValid)
    return highNibble;
  if (lowValid && !highValid)
    return lowNibble;
  if (lowValid && highValid)
    return (lowNibble < highNibble) ? lowNibble : highNibble;

  return MATRIX_MASTERS_BEND_DEFAULT;
}

static unsigned char MatrixMasters_DecodeLsbFlag(unsigned char rawByte)
{
  return (rawByte & 1u) ? 1 : 0;
}

static unsigned char MatrixMasters_DecodeMsbOnlyFlag(unsigned char rawByte)
{
  return (rawByte & 0x80) ? 1 : 0;
}

static unsigned char MatrixMasters_EncodeMsbOnlyFlag(unsigned char enabled)
{
  return enabled ? (unsigned char)0x80 : 0;
}

/* Wire byte 167: 0..15 (G00..G15); some captures store the unit in a nibble. */
static unsigned char MatrixMasters_DecodeGroupUnitByte(unsigned char rawByte)
{
  if (rawByte <= MATRIX_MASTERS_GROUP_UNIT_MAX)
    return rawByte;

  unsigned char lowNibble = (unsigned char)(rawByte & 0x0f);
  if (lowNibble <= MATRIX_MASTERS_GROUP_UNIT_MAX)
    return lowNibble;

  unsigned char highNibble = (unsigned char)((rawByte >> 4) & 0x0f);
  if (highNibble <= MATRIX_MASTERS_GROUP_UNIT_MAX)
    return highNibble;

  return 0;
}

static void MatrixMasters_SanitizeGroupFields(void)
{
  unsigned char numUnits = matrixMastersRam[MATRIX_MASTER_IDX_GROUP_NUM_UNITS];
  bool groupActive = (numUnits >= MATRIX_MASTERS_GROUP_UNITS_MIN
                      && numUnits <= MATRIX_MASTERS_GROUP_UNITS_MAX)
                     && (MatrixMasters_DecodeMsbOnlyFlag(
                             matrixMastersRam[MATRIX_MASTER_IDX_GROUP_MODE_ENABLE]) != 0);

  if (!groupActive)
  {
    matrixMastersRam[MATRIX_MASTER_IDX_GROUP_NUM_UNITS] = MATRIX_MASTERS_GROUP_UNITS_OFF;
    matrixMastersRam[MATRIX_MASTER_IDX_GROUP_UNIT_NUMBER] = 0;
    matrixMastersRam[MATRIX_MASTER_IDX_GROUP_MODE_ENABLE] = 0;
    return;
  }

  unsigned char unitNumber =
      MatrixMasters_DecodeGroupUnitByte(matrixMastersRam[MATRIX_MASTER_IDX_GROUP_UNIT_NUMBER]);
  if (unitNumber > MATRIX_MASTERS_GROUP_UNIT_MAX)
    unitNumber = MATRIX_MASTERS_GROUP_UNIT_MAX;

  matrixMastersRam[MATRIX_MASTER_IDX_GROUP_UNIT_NUMBER] = unitNumber;
  matrixMastersRam[MATRIX_MASTER_IDX_GROUP_MODE_ENABLE] = MatrixMasters_EncodeMsbOnlyFlag(1);
}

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
    LCD_PrintTempRow(1, F("Dumping Master ..."));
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
  MatrixMasters_SanitizeRam();
  matrixMastersValid = false;
  matrixMastersCapturePending = false;
  matrixMastersDawProxyPending = false;
  matrixMastersEditsDirty = false;
  matrixMastersCaptureStartedMs = 0;
}

void MatrixMasters_InitFromDefaults(void)
{
  for (unsigned char byteIndex = 0; byteIndex < MATRIX_MASTERS_SIZE; byteIndex++)
    matrixMastersRam[byteIndex] = pgm_read_byte_near(&defaultMatrixMasters[byteIndex]);
  MatrixMasters_SanitizeRam();
}

void MatrixMasters_Invalidate(void)
{
  matrixMastersValid = false;
  matrixMastersEditsDirty = false;
}

bool MatrixMasters_IsCfgMstPage(unsigned char softPage)
{
  return (softPage >= SOFT_PAGE12 && softPage <= SOFT_PAGE16);
}

void MatrixMasters_MarkEditsDirty(void)
{
  matrixMastersEditsDirty = true;
}

void MatrixMasters_SanitizeRam(void)
{
  int tuneSigned = MatrixMasters_Packed6ToSigned(matrixMastersRam[MATRIX_MASTER_IDX_MASTER_TUNE]);
  if (tuneSigned > MATRIX_MASTERS_TUNE_MAX_ABS)
    tuneSigned = MATRIX_MASTERS_TUNE_MAX_ABS;
  if (tuneSigned < -MATRIX_MASTERS_TUNE_MAX_ABS)
    tuneSigned = -MATRIX_MASTERS_TUNE_MAX_ABS;
  matrixMastersRam[MATRIX_MASTER_IDX_MASTER_TUNE] = MatrixMasters_SignedToPacked6(tuneSigned);

  int transposeSigned = MatrixMasters_Packed6ToSigned(matrixMastersRam[MATRIX_MASTER_IDX_MASTER_TRANSPOSE]);
  if (transposeSigned > MATRIX_MASTERS_TRANSPOSE_MAX_ABS)
    transposeSigned = MATRIX_MASTERS_TRANSPOSE_MAX_ABS;
  if (transposeSigned < -MATRIX_MASTERS_TRANSPOSE_MAX_ABS)
    transposeSigned = -MATRIX_MASTERS_TRANSPOSE_MAX_ABS;
  matrixMastersRam[MATRIX_MASTER_IDX_MASTER_TRANSPOSE] = MatrixMasters_SignedToPacked6(transposeSigned);

  unsigned char bendSemitones =
      MatrixMasters_DecodeBendWireByte(matrixMastersRam[MATRIX_MASTER_IDX_BEND_RANGE]);
  matrixMastersRam[MATRIX_MASTER_IDX_BEND_RANGE] = bendSemitones;

  matrixMastersRam[MATRIX_MASTER_IDX_MIDI_OMNI] =
      MatrixMasters_DecodeLsbFlag(matrixMastersRam[MATRIX_MASTER_IDX_MIDI_OMNI]);
  matrixMastersRam[MATRIX_MASTER_IDX_MIDI_CONTROLLERS] =
      MatrixMasters_DecodeLsbFlag(matrixMastersRam[MATRIX_MASTER_IDX_MIDI_CONTROLLERS]);
  matrixMastersRam[MATRIX_MASTER_IDX_MIDI_PATCH_CHG] =
      MatrixMasters_DecodeLsbFlag(matrixMastersRam[MATRIX_MASTER_IDX_MIDI_PATCH_CHG]);
  matrixMastersRam[MATRIX_MASTER_IDX_UNISON_ENABLE] =
      MatrixMasters_DecodeLsbFlag(matrixMastersRam[MATRIX_MASTER_IDX_UNISON_ENABLE]);
  matrixMastersRam[MATRIX_MASTER_IDX_VOLUME_INVERT] =
      MatrixMasters_DecodeLsbFlag(matrixMastersRam[MATRIX_MASTER_IDX_VOLUME_INVERT]);

  matrixMastersRam[MATRIX_MASTER_IDX_BANK_LOCK] =
      MatrixMasters_EncodeMsbOnlyFlag(
          MatrixMasters_DecodeMsbOnlyFlag(matrixMastersRam[MATRIX_MASTER_IDX_BANK_LOCK]));

  MatrixMasters_SanitizeGroupFields();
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

static bool MatrixMasters_ValidateChecksumAt(const byte *sysex, unsigned int dataStart, unsigned int chkIndex,
                                             unsigned int wirePackedBytes)
{
  unsigned char checksum = 0;

  for (unsigned int byteIndex = 0; byteIndex < wirePackedBytes; byteIndex++)
  {
    unsigned char lowNibble = sysex[dataStart + 2 * byteIndex] & 0x0f;
    unsigned char highNibble = sysex[dataStart + 2 * byteIndex + 1] & 0x0f;
    checksum += (highNibble << 4) | lowNibble;
  }

  return (sysex[chkIndex] == (checksum & 0x7f));
}

static void MatrixMasters_UnpackAt(const byte *sysex, unsigned int dataStart)
{
  for (unsigned char byteIndex = 0; byteIndex < MATRIX_MASTERS_SIZE; byteIndex++)
  {
    unsigned char lowNibble = sysex[dataStart + 2 * byteIndex] & 0x0f;
    unsigned char highNibble = sysex[dataStart + 2 * byteIndex + 1] & 0x0f;
    matrixMastersRam[byteIndex] = (highNibble << 4) | lowNibble;
  }
}

bool MatrixMasters_ValidatePackedSysex(const byte *packedSysex)
{
  return MatrixMasters_ValidateChecksumAt(packedSysex, MATRIX_MASTERS_SYSEX_HDR_LEN, MATRIX_MASTERS_SYSEX_CHK_IDX,
                                           MATRIX_MASTERS_SIZE);
}

#if DEBUG_master
static unsigned char MatrixMasters_DebugUnpackWireByte(const byte *sysex, unsigned int dataStart, unsigned int byteIndex)
{
  unsigned char lowNibble = sysex[dataStart + 2 * byteIndex] & 0x0f;
  unsigned char highNibble = sysex[dataStart + 2 * byteIndex + 1] & 0x0f;
  return (highNibble << 4) | lowNibble;
}

static void MatrixMasters_DebugPrintHexBytes(const __FlashStringHelper *label, const byte *sysex, unsigned int dataOffset, unsigned int count)
{
  Serial.print(label);
  for (unsigned int i = 0; i < count; i++)
  {
    if ((i & 0x0f) == 0)
    {
      Serial.println();
      Serial.print(F("    "));
    }
    if (sysex[dataOffset + i] < 0x10)
      Serial.print(F("0"));
    Serial.print(sysex[dataOffset + i], HEX);
    Serial.print(F(" "));
  }
  Serial.println();
}

void MatrixMasters_DebugAnalyzeWireFrame(const __FlashStringHelper *tag, const byte *sysex, unsigned int length)
{
  unsigned int hdrIndex = (length > 0 && sysex[0] == 0xF0) ? 1u : 0u;
  unsigned int dataStart = hdrIndex + 4;
  unsigned int chkIndex = (length >= 2) ? length - 2 : 0;
  unsigned int wirePackedBytes = 0;
  bool frameOk = false;

  if (length >= 7 && sysex[length - 1] == 0xF7 && chkIndex > dataStart
      && ((chkIndex - dataStart) & 1u) == 0)
  {
    wirePackedBytes = (chkIndex - dataStart) / 2u;
    frameOk = (sysex[hdrIndex] == MATRIX_MASTERS_SYSEX_MFG
               && sysex[hdrIndex + 1] == MATRIX_MASTERS_SYSEX_DEVICE
               && sysex[hdrIndex + 2] == MATRIX_MASTERS_SYSEX_CMD
               && sysex[hdrIndex + 3] == MATRIX_MASTERS_SYSEX_VERSION);
  }

  Serial.print(F("MST analyze "));
  Serial.print(tag);
  Serial.print(F(" len="));
  Serial.print(length, DEC);
  Serial.print(F(" packedB="));
  Serial.print(wirePackedBytes, DEC);
  Serial.print(F(" hdr="));
  Serial.println(frameOk ? F("OK") : F("bad"));

  if (!frameOk || wirePackedBytes == 0)
    return;

  unsigned char checksum = 0;
  for (unsigned int byteIndex = 0; byteIndex < wirePackedBytes; byteIndex++)
    checksum += MatrixMasters_DebugUnpackWireByte(sysex, dataStart, byteIndex);

  unsigned char chkRx = sysex[chkIndex];
  unsigned char chkCalc = checksum & 0x7f;
  Serial.print(F("  chk@"));
  Serial.print(chkIndex, DEC);
  Serial.print(F(" rx="));
  Serial.print(chkRx, DEC);
  Serial.print(F(" calc="));
  Serial.print(chkCalc, DEC);
  Serial.println(chkRx == chkCalc ? F(" OK") : F(" MISMATCH"));

  if (wirePackedBytes > MATRIX_MASTERS_SIZE)
  {
    Serial.print(F("  extra wire bytes "));
    Serial.print(MATRIX_MASTERS_SIZE, DEC);
    Serial.print(F(".."));
    Serial.print(wirePackedBytes - 1, DEC);
    Serial.println(F(" (Oberheim map ends at 171)"));
    unsigned char byte172 = MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTERS_SIZE);
    Serial.print(F("  [172] wire ext="));
    Serial.println(byte172, DEC);
    if (wirePackedBytes > MATRIX_MASTERS_SIZE + 1)
    {
      unsigned char byte173 = MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTERS_SIZE + 1);
      Serial.print(F("  [173] wire ext="));
      Serial.println(byte173, DEC);
    }
  }

  if (wirePackedBytes >= MATRIX_MASTERS_SIZE)
  {
    Serial.print(F("  [160..171] grpEnd="));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, 160), DEC);
    Serial.print(F(" bend="));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_BEND_RANGE), DEC);
    Serial.print(F(" bnkLck="));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_BANK_LOCK), DEC);
    Serial.print(F(" grpN="));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_GROUP_NUM_UNITS), DEC);
    Serial.print(F(" grpU="));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_GROUP_UNIT_NUMBER), DEC);
    Serial.print(F(" uni="));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_UNISON_ENABLE), DEC);
    Serial.print(F(" memProt="));
    Serial.println(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, 171), DEC);
    Serial.print(F("  ram[11] midiCh="));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_MIDI_CHANNEL), DEC);
    Serial.print(F(" [17..20] CC="));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_PEDAL1_CC), DEC);
    Serial.print(F(","));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_PEDAL2_CC), DEC);
    Serial.print(F(","));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_LEVER2_CC), DEC);
    Serial.print(F(","));
    Serial.print(MatrixMasters_DebugUnpackWireByte(sysex, dataStart, MATRIX_MASTER_IDX_LEVER3_CC), DEC);
    Serial.println();
  }

  if (wirePackedBytes >= 8)
  {
    unsigned int tailStart = dataStart + 2 * (wirePackedBytes - 8);
    MatrixMasters_DebugPrintHexBytes(F("  hex last 8 packed B:"), sysex, tailStart, 16);
  }

  if (wirePackedBytes >= 8)
  {
    unsigned int headCount = (wirePackedBytes >= 16) ? 16u : (2u * wirePackedBytes);
    MatrixMasters_DebugPrintHexBytes(F("  hex first 8 packed B:"), sysex, dataStart, headCount);
  }
}
#endif

static bool MatrixMasters_ParseIncomingWireFrame(const byte *sysex, unsigned int length,
                                               unsigned int *outDataStart, unsigned int *outChkIndex,
                                               unsigned int *outWirePackedBytes)
{
  if (length < MATRIX_MASTERS_SYSEX_WIRE_MIN || length > MATRIX_MASTERS_SYSEX_WIRE_MAX
      || sysex[length - 1] != 0xF7)
  {
#if DEBUG_master
    if (matrixMastersCapturePending)
      MatrixMasters_DebugAnalyzeWireFrame(F("parse:len/F7"), sysex, length);
#endif
    return false;
  }

  unsigned int hdrIndex = (sysex[0] == 0xF0) ? 1u : 0u;
  if (sysex[hdrIndex] != MATRIX_MASTERS_SYSEX_MFG
      || sysex[hdrIndex + 1] != MATRIX_MASTERS_SYSEX_DEVICE
      || sysex[hdrIndex + 2] != MATRIX_MASTERS_SYSEX_CMD
      || sysex[hdrIndex + 3] != MATRIX_MASTERS_SYSEX_VERSION)
  {
#if DEBUG_master
    if (matrixMastersCapturePending)
      MatrixMasters_DebugAnalyzeWireFrame(F("parse:hdr"), sysex, length);
#endif
    return false;
  }

  unsigned int dataStart = hdrIndex + 4;
  unsigned int chkIndex = length - 2;
  if (chkIndex <= dataStart || ((chkIndex - dataStart) & 1u) != 0)
  {
#if DEBUG_master
    if (matrixMastersCapturePending)
      MatrixMasters_DebugAnalyzeWireFrame(F("parse:chkpos"), sysex, length);
#endif
    return false;
  }

  unsigned int wirePackedBytes = (chkIndex - dataStart) / 2u;
  if (wirePackedBytes < MATRIX_MASTERS_SIZE
      || wirePackedBytes > MATRIX_MASTERS_SYSEX_WIRE_PACKED_MAX)
  {
#if DEBUG_master
    if (matrixMastersCapturePending)
      MatrixMasters_DebugAnalyzeWireFrame(F("parse:packedB"), sysex, length);
#endif
    return false;
  }

  *outDataStart = dataStart;
  *outChkIndex = chkIndex;
  *outWirePackedBytes = wirePackedBytes;
  return true;
}

bool MatrixMasters_TryImportIncomingSysex(const byte *sysex, unsigned int length, bool validateChecksum,
                                          bool persistToEeprom)
{
  unsigned int dataStart;
  unsigned int chkIndex;
  unsigned int wirePackedBytes;

  if (!MatrixMasters_ParseIncomingWireFrame(sysex, length, &dataStart, &chkIndex, &wirePackedBytes))
    return false;

  if (validateChecksum && !MatrixMasters_ValidateChecksumAt(sysex, dataStart, chkIndex, wirePackedBytes))
  {
#if DEBUG_master
    if (matrixMastersCapturePending)
      MatrixMasters_DebugAnalyzeWireFrame(F("parse:checksum"), sysex, length);
#endif
    return false;
  }

  MatrixMasters_UnpackAt(sysex, dataStart);
  MatrixMasters_SanitizeRam();
  if (persistToEeprom)
    MatrixMasters_StoreToEeprom();
  matrixMastersValid = true;
  matrixMastersEditsDirty = false;
#if DEBUG_master
  MatrixMasters_DebugAnalyzeWireFrame(F("import:ok"), sysex, length);
#endif
  return true;
}

bool MatrixMasters_TryImportPackedSysex(const byte *packedSysex, bool validateChecksum)
{
  return MatrixMasters_TryImportIncomingSysex(packedSysex, MATRIX_MASTERS_SYSEX_SIZE, validateChecksum, true);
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
  bool captureJustFinished = matrixMastersCapturePending;

  matrixMastersCapturePending = false;

  if (matrixMastersDawProxyPending)
  {
    matrixMastersDawProxyPending = false;
    MatrixMasters_SendToInterface(INTERFACE_SERIAL3);
  }
  else if (captureJustFinished && SoftPanel.Mode == Cfg)
  {
    matrixMastersEditsDirty = false;
    SoftPanel.IsNewPage = 1;
    LCD_PrintTempRow(1, F("Masters GET OK"));
    elapsedTime = 0;
    app_flags.Display_DIN_Req = 1;
  }
}

bool MatrixMasters_TryEnterFromCfgHub(void)
{
  if (!MatrixMasters_CanAccessMenu())
  {
    LCD_PrintTempRow(1, F("No M1000 on port A"));
    elapsedTime = 0;
    return false;
  }

  MatrixMasters_RequestCaptureOnPortA();
  return true;
}

void MatrixMasters_ExitToCfgHub(void)
{
  if (!MatrixMasters_CanAccessMenu() || matrixMastersCapturePending || !matrixMastersEditsDirty)
    return;

  if (!matrixMastersValid)
  {
    matrixMastersEditsDirty = false;
    LCD_PrintTempRow(1, F("GET failed: no SND"));
    elapsedTime = 0;
    app_flags.Display_DIN_Req = 1;
    return;
  }

  MatrixMasters_SanitizeRam();
  MatrixMasters_StoreToEeprom();
  matrixMastersEditsDirty = false;
  MatrixMasters_SendSysex(matrixMastersRam, false, INTERFACE_SERIAL1, false);
  LCD_PrintTempRow(1, F("Masters -> port A"));
  elapsedTime = 0;
  app_flags.Display_DIN_Req = 1;
}

void MatrixMasters_RequestCaptureOnPortA(void)
{
  if (!MatrixMasters_CanAccessMenu())
    return;

  matrixMastersHadValidBeforeCapture = matrixMastersValid;
  matrixMastersCapturePending = true;
  matrixMastersCaptureStartedMs = millis();
#if DEBUG_master
  Serial.println(F("MST RequestCaptureOnPortA"));
#endif
  LCD_PrintTempRow(1, F("GET from port A..."));
  elapsedTime = 0;
  app_flags.Display_DIN_Req = 1;
  MIDI_RequestMastersParameters(INTERFACE_SERIAL1);
}

void MatrixMasters_HandleDawRequest(void)
{
  if (!MatrixMasters_CanAccessMenu())
    return;

  matrixMastersDawProxyPending = true;
  MatrixMasters_RequestCaptureOnPortA();
}

void MatrixMasters_ShowCaptureStatus(const __FlashStringHelper *row1Text)
{
  if (SoftPanel.Mode != Cfg)
    return;
  LCD_PrintTempRow(1, row1Text);
  elapsedTime = 0;
  app_flags.Display_DIN_Req = 1;
}

void MatrixMasters_PollCapture(void)
{
  if (!matrixMastersCapturePending)
    return;

  if ((millis() - matrixMastersCaptureStartedMs) > MATRIX_MASTERS_CAPTURE_TIMEOUT_MS)
  {
    bool hadValidBeforeCapture = matrixMastersHadValidBeforeCapture;
    MatrixMasters_CancelPending();
    if (!hadValidBeforeCapture)
      matrixMastersValid = false;
    if (SoftPanel.Mode == Cfg)
    {
      if (hadValidBeforeCapture)
        MatrixMasters_ShowCaptureStatus(F("GET timeout port A"));
      else
        MatrixMasters_ShowCaptureStatus(F("No Masters received"));
    }
  }
}

void MatrixMasters_CommitEdits(bool showPortAStatus)
{
  if (!MatrixMasters_CanAccessMenu() || matrixMastersCapturePending)
    return;

  MatrixMasters_SanitizeRam();
  MatrixMasters_StoreToEeprom();
  matrixMastersEditsDirty = false;
  MatrixMasters_SendSysex(matrixMastersRam, false, INTERFACE_SERIAL1, false);
  if (showPortAStatus)
  {
    LCD_PrintTempRow(1, F("Masters -> port A"));
    elapsedTime = 0;
    app_flags.Display_DIN_Req = 1;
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

  MatrixMasters_SanitizeRam();
  MatrixMasters_SendToMatrixDevice(MATRIX_DEVICE_A, true);
  MatrixMasters_SendToMatrixDevice(MATRIX_DEVICE_B, false);
#if SOFTSERIAL_ENABLED
  MatrixMasters_SendToMatrixDevice(MATRIX_DEVICE_C, false);
  MatrixMasters_SendToMatrixDevice(MATRIX_DEVICE_D, false);
#endif
  matrixMastersEditsDirty = false;
  LCD_PrintTempRow(1, F("Masters -> all 1K"));
  elapsedTime = 0;
}

void MatrixMasters_ApplyTemplateToPortA(void)
{
  if (!MatrixMasters_CanAccessMenu())
    return;

  MatrixMasters_InitFromDefaults();
  MatrixMasters_StoreToEeprom();
  matrixMastersValid = false;
  matrixMastersEditsDirty = false;
  MatrixMasters_SendSysex(defaultMatrixMasters, true, INTERFACE_SERIAL1, false);
  LCD_PrintTempRow(1, F("Masters -> port A"));
  elapsedTime = 0;
}
