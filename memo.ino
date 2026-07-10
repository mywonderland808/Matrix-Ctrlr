/*
   memo.ino
   Manage read/write into external/internal EEPROM 24LC512 Microchip

   Created by Julien VOIRIN on 07/02/11. on midibox plateform
   Copyright 2017 Alpes Machines. All rights reserved.

*/

// TWI and Wire http://playground.arduino.cc/Main/WireLibraryDetailedReference


/////////////////////////////////////////////////////////////////////////////
// Include files
/////////////////////////////////////////////////////////////////////////////
//#include <cmios.h>
#include <EEPROM.h>
#include <EEPROM24LC256_512.h>
#include <Wire.h>
#include "chaosmatrix.h"
#include "device.h"
#include "define.h"
#include "matrix_masters.h"
#include "din.h"
#include "memo.h"
#include "hostlink.h"
#include "lcd.h"
#include "factory_patch.h"
#include "softpanel.h"
#include "seq.h"
#include "ui_patch.h"
#include "arp.h"


/////////////////////////////////////////////////////////////////////////////
// Global Variables
/////////////////////////////////////////////////////////////////////////////
// the patch structure (could also be located somewhere else, depending on
// where and how you are storing values in RAM)
unsigned char dataPage[128]; // ext EEPROM
unsigned char ToneName[8];

void Memo_ClampBankPatch(unsigned char *bank, unsigned char *patch)
{
  if (*bank > uBANK_MAX)
    *bank = uBANK_MAX;
  if (*patch > uPATCH_MAX)
    *patch = uPATCH_MAX;
}

unsigned char Memo_DeviceIndexValid(unsigned char device)
{
  return (unsigned char)(device <= MATRIX_DEVICE_D);
}

/////////////////////////////////////////////////////////
// This function read a patch stored into BS
// This function loads the patch structure from EEPROM/BankStick
/////////////////////////////////////////////////////////
unsigned char PATCH_Load(unsigned char bank, unsigned char patch)
{
  unsigned char i;

  Memo_ClampBankPatch(&bank, &patch);

  // offset page = patch + 100 x bank, car il y a 100 patch par bank
  if (bank < 5)
  {
#if DEBUG_eeprom
    Serial.print(F("Patch Load()/ (extEEPROM)/ paging / offset = ")); Serial.print(patch + (bank * 100), DEC); Serial.println(F(", mem_02"));
#endif

    mem_0.readPage(patch + (bank * 100), dataPage); // mem1 page addr = 0 ... 511
    for (i = 8; i < 134; i++)
      EditBufferOrig[i] = dataPage[i - 8]; // data of EditBufferOrig

    mem_1.readPage(patch + (bank * 100), dataPage); // mem2 page addr = 0 ... 511
    for (i = 0; i < 8; i++)
      EditBufferOrig[i] = dataPage[i]; // patchname of EditBufferOrig

    UnisonDetuneOrig = dataPage[8]; // unison data

    for (i = 0; i < 20; i++)
      ArpParametersOrig[i] = dataPage[i + 9]; // arp data

    for (i = 0; i < 32; i++) {
      sequenceOrig[i][0] = dataPage[i + 29];
      sequenceOrig[i][1] = dataPage[i + 29 + 32]; // seq data
    }

    SeqPreset_MigrateArpOrigIfLegacyBankstick(dataPage[126]);
    RouterSplit_MigrateArpOrigIfLegacyBankstick(dataPage[127]);

  }
  else
  {
#if DEBUG_eeprom
    Serial.print(F("Patch Load()/ (extEEPROM)/ paging / offset = ")); Serial.print(patch + (bank * 100), DEC); Serial.println(F(", mem_24"));
#endif

    mem_2.readPage(patch + ((bank - 5) * 100), dataPage); // page addr = 0 ... 511
    for (i = 8; i < 134; i++)
      EditBufferOrig[i] = dataPage[i - 8]; // data

    mem_3.readPage(patch + ((bank - 5) * 100), dataPage);
    for (i = 0; i < 8; i++)
      EditBufferOrig[i] = dataPage[i]; // patchname

    UnisonDetuneOrig = dataPage[8];

    for (i = 0; i < 20; i++)
      ArpParametersOrig[i] = dataPage[i + 9];

    for (i = 0; i < 32; i++) {
      sequenceOrig[i][0] = dataPage[i + 29];
      sequenceOrig[i][1] = dataPage[i + 29 + 32]; // seq data
    }

    SeqPreset_MigrateArpOrigIfLegacyBankstick(dataPage[126]);
    RouterSplit_MigrateArpOrigIfLegacyBankstick(dataPage[127]);

  }
  return 1;

}

///////////////////////////////////////////////////////////////////////////////
// This function stores the patch structure into EEPROM/BankStick
///////////////////////////////////////////////////////////////////////////////
unsigned char PATCH_Store(unsigned char bank, unsigned char patch, bool method)
{
  unsigned char i;

  Memo_ClampBankPatch(&bank, &patch);

  // trick:
  // we could use 2 pages to store the 256 bytes as 2x128 but that cost twice RAM
  // hence it is cheaper to use twice same RAM
  // time to write into EEPROM is the same. Ratio Cost/Time better this way

  if (method == PAGING) // fast writing
  {
    // NOTA : page offset = patch + 100xbank
    if (bank < 5)
    {
      for (i = 8; i < 134; i++)
        dataPage[i - 8] = EditBufferOrig[i]; // tone of EditBuffer[device]
      dataPage[126] = dataPage[127] = 0; // 2 free bytes

      mem_0.writePage(patch + (bank * 100), dataPage );

      for (i = 0; i < 8; i++)
        dataPage[i] = EditBufferOrig[i]; // patchname of EditBuffer[device]

      dataPage[8] = UnisonDetuneOrig; // unison data

      for (i = 0; i < 20; i++)
        dataPage[i + 9] = ArpParametersOrig[i]; // arp data

      for (i = 0; i < 32; i++) {
        dataPage[i + 29] = sequenceOrig[i][0]; // seq data
        dataPage[i + 29 + 32] = sequenceOrig[i][1];
      }

      dataPage[126] = SEQ_PRESET_BANKSTICK_LAYOUT_MARKER;
      dataPage[127] = ROUTER_SPLIT_BANKSTICK_LAYOUT_MARKER;

      mem_1.writePage(patch + (bank * 100), dataPage );

#if DEBUG_eeprom
      Serial.print(F("Patch Store()/ extEEPROM paging FAST / offset = ")); Serial.print(patch + (bank * 100), DEC); Serial.println(F("/ mem_02"));
#endif

    }
    else
    {
      for (i = 8; i < 134; i++)
        dataPage[i - 8] = EditBufferOrig[i]; // tone
      dataPage[126] = dataPage[127] = 0; // free bytes

      mem_2.writePage(patch + ((bank - 5) * 100), dataPage );

      for (i = 0; i < 8; i++)
        dataPage[i] = EditBufferOrig[i]; // name

      dataPage[8] = UnisonDetuneOrig; // unison data

      for (i = 0; i < 20; i++)
        dataPage[i + 9] = ArpParametersOrig[i]; // arp data

      for (i = 0; i < 32; i++) {
        dataPage[i + 29] = sequenceOrig[i][0]; // seq data
        dataPage[i + 29 + 32] = sequenceOrig[i][1];
      }

      dataPage[126] = SEQ_PRESET_BANKSTICK_LAYOUT_MARKER;
      dataPage[127] = ROUTER_SPLIT_BANKSTICK_LAYOUT_MARKER;

      mem_3.writePage(patch + ((bank - 5) * 100), dataPage );

#if DEBUG_eeprom
      Serial.print(F("Patch Store()/ extEEPROM/ paging FAST / offset = ")); Serial.print(patch + (bank * 100), DEC); Serial.println(F("/ mem_24"));
#endif

    }
    return 1;
  }
  else // normal behaviour of original library, write byte to byte (slow)
  {
    // NOTA : page offset = patch + 100xbank
    if (bank < 5)
    {
      for (i = 8; i < 134; i++)
        dataPage[i - 8] = EditBufferOrig[i]; // data of EditBuffer[device]

      for (i = 0; i < 128; i++)
        mem_0.writeByte(bank * 100 * 128 + patch * 128 + i, dataPage[i] );

#if DEBUG_eeprom
      Serial.print(F("Patch StoreBYTE() extEEPROM mem_0 offset = ")); Serial.println(bank * 100 * 128 + patch * 128 , DEC);
#endif

      for (i = 0; i < 8; i++)
        dataPage[i] = EditBufferOrig[i]; // patchname of EditBuffer[device]

      dataPage[8] = UnisonDetuneOrig; // unison data

      for (i = 0; i < 20; i++)
        dataPage[i + 9] = ArpParametersOrig[i]; // arp data

      for (i = 0; i < 32; i++) {
        dataPage[i + 29] = sequenceOrig[i][0]; // seq data
        dataPage[i + 29 + 32] = sequenceOrig[i][1];
      }

      dataPage[126] = SEQ_PRESET_BANKSTICK_LAYOUT_MARKER;
      dataPage[127] = ROUTER_SPLIT_BANKSTICK_LAYOUT_MARKER;

      for (i = 0; i < 128; i++)
        mem_1.writeByte(bank * 100 * 128 + patch * 128 + i, dataPage[i] );

#if DEBUG_eeprom
      Serial.print(F("Patch StoreBYTE() extEEPROM mem_1 offset = ")); Serial.println(bank * 100 * 128 + patch * 128 , DEC);
#endif

    }
    else
    {
      for (i = 8; i < 134; i++)
        dataPage[i - 8] = EditBufferOrig[i]; // patch data

      for (i = 0; i < 128; i++)
        mem_2.writeByte(bank * 100 * 128 + patch * 128 + i, dataPage[i] );

#if DEBUG_eeprom
      Serial.print(F("Patch StoreBYTE() extEEPROM mem_2 offset = ")); Serial.println(bank * 100 * 128 + patch * 128  , DEC);
#endif

      for (i = 0; i < 8; i++)
        dataPage[i] = EditBufferOrig[i]; // patch name

      dataPage[8] = UnisonDetuneOrig; // unison data

      for (i = 0; i < 20; i++)
        dataPage[i + 9] = ArpParametersOrig[i]; // arp data

      for (i = 0; i < 32; i++) {
        dataPage[i + 29] = sequenceOrig[i][0]; // seq data
        dataPage[i + 29 + 32] = sequenceOrig[i][1];
      }

      dataPage[126] = SEQ_PRESET_BANKSTICK_LAYOUT_MARKER;
      dataPage[127] = ROUTER_SPLIT_BANKSTICK_LAYOUT_MARKER;

      for (i = 0; i < 128; i++)
        mem_3.writeByte(bank * 100 * 128 + patch * 128 + i, dataPage[i] );

#if DEBUG_eeprom
      Serial.print(F("Patch StoreBYTE() extEEPROM mem_3 offset = ")); Serial.println(bank * 100 * 128 + patch * 128 , DEC);
#endif
    }

    return 2;
  }

}

/////////////////////////////////////////////////////////////////////////////
/// read a patch from a BS
/////////////////////////////////////////////////////////////////////////////
void Read_Patch_From_BS(unsigned char device, unsigned char bank, unsigned char patch)
{
  unsigned char j;

  if (!Memo_DeviceIndexValid(device))
    return;

  Memo_ClampBankPatch(&bank, &patch);
  PATCH_Load(bank, patch); // we feed the  arrays[]

  // matrix patch
  for ( j = 0; j < 134; j++)
    EditBuffer[device][j] = EditBufferOrig[j];

  // unison detune
#if GliGliON
  if (UnisonDetuneOrig > UDETUNE_MAX) // limit
    UnisonDetuneOrig = UDETUNE_MAX;
  UnisonDetune[device] = UnisonDetuneOrig;
#else
  UnisonDetune[device] = UnisonDetuneOrig = 0;
#endif

  /* ARP/SEQ are global performance presets (arpseq_presets), not per-patch: do NOT push the
     patch's arp/seq bytes into the live ui_ and sequence state. ArpParametersOrig/sequenceOrig
     stay loaded (above, via PATCH_Load) only for bankstick round-trip + legacy migration. */


  //	Recall_LastBankPatch_from_EEPROM(); // <-- do not enable this here, it creates a loop on uBS uPatch[device]
  //UpdateDinStates(); // separate call

#if DEBUG_eeprom
  Serial.print(F("Read_Patch_From_BS()/ extEEPROM")); Serial.print(F(" / device = ")); Serial.print(device + 0x0a, HEX); Serial.print(F(" / bank = ")); Serial.print(bank, DEC); Serial.print(F(" / patch = " )); Serial.println(patch, DEC);
  Serial.print(F("EditBuffer[device][] = { "));
  for (j = 0; j < 134; j++) {
    Serial.print(EditBuffer[device][j], HEX); Serial.print(F(" "));
  }
  Serial.println(F("}/ end"));

  Serial.print(F("UnisonDetune[device] =  ")); Serial.println(UnisonDetune[device], DEC);

  Serial.print(F("ArpParameters[device][] = { "));
  for (j = 0; j < 20; j++) {
    Serial.print(ArpParameters[device][j], DEC); Serial.print(F(", "));
  }
  Serial.println(F("} "));

  Serial.print(F("sequence[] = { "));
  for (j = 0; j < 32; j++) {
    Serial.print(F("("));
    Serial.print(sequence[j][0], DEC); Serial.print(F(", "));
    Serial.print(sequence[j][1], DEC); Serial.print(F("), "));
  }
  Serial.println(F("} "));
#endif

  SoftPanel_ClearKeyArmOverlays();
}

/////////////////////////////////////////////////////////////////////////////
/// write a single patch to a BS
/////////////////////////////////////////////////////////////////////////////
void Write_Patch_To_BS(unsigned char device, unsigned char bank, unsigned char patch)
{
  unsigned char j;

  if (!Memo_DeviceIndexValid(device))
    return;

  Memo_ClampBankPatch(&bank, &patch);

  for ( j = 0; j < 134; j++)
    EditBufferOrig[j] = EditBuffer[device][j];

  // unison detune
#if GliGliON
  UnisonDetuneOrig = UnisonDetune[device];
#else
  UnisonDetuneOrig = 0;
#endif

  // arp parameters
  //ArpParameters_Store(device); // place the indiv var into the array, then cpy arrays between them
  for ( j = 0; j < 20; j++)
    ArpParametersOrig[j] = ArpParameters[device][j];

  for ( j = 0; j < 32; j++)
  {
    sequenceOrig[j][0] = sequence[j][0];
    sequenceOrig[j][1] = sequence[j][1];
  }

#if DEBUG_eeprom
  Serial.print(F("Write_Patch_To_BS()")); Serial.print(F(" / device = ")); Serial.print(device + 0x0a, HEX); Serial.print(F(" / bank = ")); Serial.print(bank, DEC); Serial.print(F(" / patch = " )); Serial.println(patch, DEC);
  Serial.print(F("EditBufferOrig[] = { "));
  for (j = 0; j < 134; j++) {
    Serial.print(EditBufferOrig[j], HEX); Serial.print(F(" "));
  }
  Serial.println(F("}/ end"));

  Serial.print(F("UnisonDetuneOrig =  ")); Serial.println(UnisonDetuneOrig, DEC);

  Serial.print(F("ArpParametersOrig[] = { "));
  for (j = 0; j < 20; j++) {
    Serial.print(ArpParametersOrig[j], DEC); Serial.print(F(", "));
  }
  Serial.println(F("} "));

  Serial.print(F("sequenceOrig[] = { "));
  for (j = 0; j < 32; j++) {
    Serial.print(F("(")); Serial.print(sequenceOrig[j][0], DEC); Serial.print(F("; ")); Serial.print(sequenceOrig[j][1], DEC); Serial.print(F("), "));
  }
  Serial.println(F("} "));
#endif

  //PATCH_Store(bank, patch, BITING);
  PATCH_Store(bank, patch, PAGING);

  //Store_LastBankPatch_to_EEPROM(device, bank, patch);

#if DEBUG_eeprom
  Serial.print(F("END OF Write_Patch_To_BS()")); Serial.print(F(" / bank = ")); Serial.print(bank, DEC); Serial.print(F(" / patch = " )); Serial.println(patch, DEC);
#endif
}

/////////////////////////////////////////////////////////////////////////////
/// write a bank dump (several patches) in the 24LC512 : DON'T DEBUG SYSEXHANDLER OR WON'T WORK
/////////////////////////////////////////////////////////////////////////////
void Write_Bank_To_BS(unsigned char device, unsigned char bank, unsigned char patch)
{
  unsigned char j;

  if (!Memo_DeviceIndexValid(device))
    return;

  Memo_ClampBankPatch(&bank, &patch);

#if DEBUG_eeprom
  Serial.print(F("Write_Bank_To_BS()/ device = ")); Serial.print(device, DEC); Serial.print(F("/ bank = ")); Serial.print(bank, DEC); Serial.print(F("/ patch = ")); Serial.println(patch, DEC);
  Serial.println();
#endif

  for ( j = 0; j < 134; j++)
    EditBufferOrig[j] = EditBuffer[device][j];

#if GliGliON
  UnisonDetuneOrig = UnisonDetune[device];
#else
  UnisonDetuneOrig = 0;
#endif

  for ( j = 0; j < 20; j++)
    ArpParametersOrig[j] = ArpParameters[device][j];

  for ( j = 0; j < 32; j++)
  {
    sequenceOrig[j][0] = sequence[j][0];
    sequenceOrig[j][1] = sequence[j][1];
  }

  // section below removed in 1.02c
  // when GET, set this section. Using a tag like MIDI_REceivingBank wouldn't work
  // when uploading bank from computer :
  // INIT, to load the default into Orig, then dump Matrix6 sysex bank from the computer
  // If dumping Matrix Ctrlr bank, don't INIT.
  // in order : arp, unison, seq, patch

  PATCH_Store(bank, patch, PAGING);

  //          for (unsigned char i = 0; i < 128; i++)
  //        dataPage[i] = EditBuffer[device][i+8]; // data of EditBuffer[device]
  //
  //      mem_0.writePage(patch + (bank * 100), dataPage );

#if DEBUG_eeprom
  Serial.print(F("END OF Write_Bank_To_BS()/ device = ")); Serial.print(device + 0x0a, HEX); Serial.print(F("/ bank = ")); Serial.print(bank, DEC); Serial.print(F("/ patch = ")); Serial.println(patch, DEC);
  Serial.println();
#endif
}

/////////////////////////////////////////////////////////////////////////////
//
////////////////////////////////////////////////////////////////////////////
static void Write_Bankstick_MetadataFromEditBuffer(unsigned char device, unsigned char bank, unsigned char patch)
{
  unsigned char i;

  Memo_ClampBankPatch(&bank, &patch);

  for (i = 0; i < 8; i++)
    dataPage[i] = EditBuffer[device][i];

#if GliGliON
  dataPage[8] = EditBuffer[device][8];
#else
  dataPage[8] = 0;
#endif

  for (i = 0; i < 20; i++)
    dataPage[i + 9] = ArpParameters[device][i];

  for (i = 0; i < 32; i++)
  {
    dataPage[i + 29] = sequence[i][0];
    dataPage[i + 29 + 32] = sequence[i][1];
  }

  dataPage[126] = SEQ_PRESET_BANKSTICK_LAYOUT_MARKER;
  dataPage[127] = ROUTER_SPLIT_BANKSTICK_LAYOUT_MARKER;

  if (bank < 5)
    mem_1.writePage(patch + (bank * 100), dataPage);
  else
    mem_3.writePage(patch + ((bank - 5) * 100), dataPage);
}

static MemoWritePending memoWritePending;
static bool memoWritePendingValid;

static void Memo_SnapshotDeviceIntoPending(unsigned char deviceIndex, MemoWritePending *pending)
{
  unsigned char byteIndex;

  for (byteIndex = 0; byteIndex < 134; ++byteIndex)
    pending->editBuffer[byteIndex] = EditBuffer[deviceIndex][byteIndex];

#if GliGliON
  pending->unisonDetune = UnisonDetune[deviceIndex];
#else
  pending->unisonDetune = 0;
#endif

  for (byteIndex = 0; byteIndex < 20; ++byteIndex)
    pending->arpParams[byteIndex] = ArpParameters[deviceIndex][byteIndex];

  for (byteIndex = 0; byteIndex < 32; ++byteIndex)
  {
    pending->seq[byteIndex][0] = sequence[byteIndex][0];
    pending->seq[byteIndex][1] = sequence[byteIndex][1];
  }
}

static void Memo_WriteMetadataPageFromPending(const MemoWritePending *pending)
{
  unsigned char byteIndex;
  unsigned char bank = pending->bank;
  unsigned char patch = pending->patch;

  Memo_ClampBankPatch(&bank, &patch);

  for (byteIndex = 0; byteIndex < 8; ++byteIndex)
    dataPage[byteIndex] = pending->editBuffer[byteIndex];

#if GliGliON
  dataPage[8] = pending->editBuffer[8];
#else
  dataPage[8] = 0;
#endif

  for (byteIndex = 0; byteIndex < 20; ++byteIndex)
    dataPage[byteIndex + 9] = pending->arpParams[byteIndex];

  for (byteIndex = 0; byteIndex < 32; ++byteIndex)
  {
    dataPage[byteIndex + 29] = pending->seq[byteIndex][0];
    dataPage[byteIndex + 29 + 32] = pending->seq[byteIndex][1];
  }

  dataPage[126] = SEQ_PRESET_BANKSTICK_LAYOUT_MARKER;
  dataPage[127] = ROUTER_SPLIT_BANKSTICK_LAYOUT_MARKER;

  if (bank < 5)
    mem_1.writePage(patch + (bank * 100), dataPage);
  else
    mem_3.writePage(patch + ((bank - 5) * 100), dataPage);
}

static void Memo_FlushPendingBankstickWrite(void)
{
  unsigned char byteIndex;
  unsigned char bank;
  unsigned char patch;

  if (!memoWritePendingValid)
    return;

  /* Flag is cleared AFTER the I2C writes below, not before.
     If Wire times out mid-write, the flag stays set and Memo_ServicePendingBankstickWrite
     retries on the next main-loop pass. Writing the same snapshot twice is safe: both
     writePage calls and PATCH_Store are idempotent for identical data.
     If a new Memo_QueueBankstickWrite arrives before the retry, it overwrites the struct
     and resets the flag — the newer request supersedes the failed one (last-write-wins). */
  bank = memoWritePending.bank;
  patch = memoWritePending.patch;
  Memo_ClampBankPatch(&bank, &patch);

  if (memoWritePending.writeMode == MEMO_BS_WRITE_FULL)
  {
    for (byteIndex = 0; byteIndex < 134; ++byteIndex)
      EditBufferOrig[byteIndex] = memoWritePending.editBuffer[byteIndex];

    UnisonDetuneOrig = memoWritePending.unisonDetune;

    for (byteIndex = 0; byteIndex < 20; ++byteIndex)
      ArpParametersOrig[byteIndex] = memoWritePending.arpParams[byteIndex];

    for (byteIndex = 0; byteIndex < 32; ++byteIndex)
    {
      sequenceOrig[byteIndex][0] = memoWritePending.seq[byteIndex][0];
      sequenceOrig[byteIndex][1] = memoWritePending.seq[byteIndex][1];
    }

    PATCH_Store(bank, patch, PAGING);
  }
  else
  {
    for (byteIndex = 8; byteIndex < 134; ++byteIndex)
      dataPage[byteIndex - 8] = memoWritePending.editBuffer[byteIndex];

    if (bank < 5)
      mem_0.writePage(patch + (bank * 100), dataPage);
    else
      mem_2.writePage(patch + ((bank - 5) * 100), dataPage);

    Memo_WriteMetadataPageFromPending(&memoWritePending);
  }

  memoWritePendingValid = false;

#if DEBUG_eeprom
  Serial.print(F("Memo_FlushPendingBankstickWrite mode="));
  Serial.print(memoWritePending.writeMode, DEC);
  Serial.print(F(" bank="));
  Serial.print(bank, DEC);
  Serial.print(F(" patch="));
  Serial.println(patch, DEC);
#endif
}

void Memo_QueueBankstickWrite(unsigned char deviceIndex, unsigned char bank, unsigned char patch,
                              unsigned char writeMode)
{
  if (!Memo_DeviceIndexValid(deviceIndex))
    return;

  Memo_ClampBankPatch(&bank, &patch);
  memoWritePending.device = deviceIndex;
  memoWritePending.bank = bank;
  memoWritePending.patch = patch;
  memoWritePending.writeMode = writeMode;
  Memo_SnapshotDeviceIntoPending(deviceIndex, &memoWritePending);
  memoWritePendingValid = true;
}

void Memo_ServicePendingBankstickWrite(void)
{
  Memo_FlushPendingBankstickWrite();
}

/////////////////////////////////////////////////////////////////////////////
// Bankstick page writers (host USB import + FORMAT)
/////////////////////////////////////////////////////////////////////////////
void PATCH_BuildDefaultMetadataPage(const unsigned char nameBytes[8])
{
  unsigned char byteIndex;

  for (byteIndex = 0; byteIndex < 8; byteIndex++)
    dataPage[byteIndex] = nameBytes[byteIndex];

  dataPage[8] = 0;

  for (byteIndex = 0; byteIndex < 20; byteIndex++)
    dataPage[byteIndex + 9] = pgm_read_byte_near(&Default_ArpParameters[byteIndex][0]);

  for (byteIndex = 0; byteIndex < 32; byteIndex++)
  {
    dataPage[byteIndex + 29] = pgm_read_byte_near(&Default_Sequence[3][byteIndex][0]);
    dataPage[byteIndex + 29 + 32] = pgm_read_byte_near(&Default_Sequence[3][byteIndex][1]);
  }

  for (byteIndex = 0; byteIndex < 34; byteIndex++)
    dataPage[byteIndex + 29 + 32 + 32] = 0;

  dataPage[126] = SEQ_PRESET_BANKSTICK_LAYOUT_MARKER;
  dataPage[127] = ROUTER_SPLIT_BANKSTICK_LAYOUT_MARKER;
}

void PATCH_StoreTonePage(unsigned char bank, unsigned char patch, const unsigned char toneBytes126[126])
{
  unsigned char byteIndex;

  Memo_ClampBankPatch(&bank, &patch);

  for (byteIndex = 0; byteIndex < 126; byteIndex++)
    dataPage[byteIndex] = toneBytes126[byteIndex];
  dataPage[126] = dataPage[127] = 0;

  if (bank < 5)
    mem_0.writePage(patch + (bank * 100), dataPage);
  else
    mem_2.writePage(patch + ((bank - 5) * 100), dataPage);
  HostLink_Service();
}

void PATCH_StoreHostImportPage(unsigned char bank, unsigned char patch, const unsigned char voiceBytes134[134])
{
  unsigned char byteIndex;

  Memo_ClampBankPatch(&bank, &patch);

  for (byteIndex = 8; byteIndex < 134; byteIndex++)
    dataPage[byteIndex - 8] = voiceBytes134[byteIndex];
  dataPage[126] = dataPage[127] = 0;

  if (bank < 5)
    mem_0.writePage(patch + (bank * 100), dataPage);
  else
    mem_2.writePage(patch + ((bank - 5) * 100), dataPage);
  HostLink_Service();

  PATCH_BuildDefaultMetadataPage(voiceBytes134);

  if (bank < 5)
    mem_1.writePage(patch + (bank * 100), dataPage);
  else
    mem_3.writePage(patch + ((bank - 5) * 100), dataPage);
  HostLink_Service();
}

void PATCH_UpdatePatchNameBytes(unsigned char bank, unsigned char patch, const unsigned char nameBytes[8])
{
  unsigned char byteIndex;

  Memo_ClampBankPatch(&bank, &patch);

  if (bank < 5)
    mem_1.readPage(patch + (bank * 100), dataPage);
  else
    mem_3.readPage(patch + ((bank - 5) * 100), dataPage);

  for (byteIndex = 0; byteIndex < 8; byteIndex++)
    dataPage[byteIndex] = nameBytes[byteIndex];

  if (bank < 5)
    mem_1.writePage(patch + (bank * 100), dataPage);
  else
    mem_3.writePage(patch + ((bank - 5) * 100), dataPage);
}

static void memo_lcd_progress_ext_page(unsigned int page)
{
  lcd.setCursor(0, 1);
  lcd.print(F("Page "));
  LCD_PrintBCD3(page);
  LCD_PadRow(1, 9);
}

static void memo_lcd_progress_int_addr(unsigned int addr)
{
  unsigned char column;

  lcd.setCursor(0, 1);
  lcd.print(F("Addr "));
  column = 5;
  lcd.print(addr);
  if (addr >= 1000)
    column += 4;
  else if (addr >= 100)
    column += 3;
  else if (addr >= 10)
    column += 2;
  else
    column++;
  LCD_PadRow(1, column);
}

/////////////////////////////////////////////////////////////////////////////
// FORMAT Fac (optional): ROM catalog names on mem_1/mem_3; mem_0/mem_2 tones unchanged.
/////////////////////////////////////////////////////////////////////////////
void FactoryPresetNames_WriteToBankstick(void)
{
  unsigned char bank;
  unsigned char patch;
  unsigned char nameBytes[8];

  LCD_Clear();
  LCD_PrintRow(0, F("Init factory names  "));
  LCD_PrintRow(1, F("Banks 0-1 then ROM  "));
  elapsedTime = 0;

  Write_Default_Patchname(MATRIX_1000, 0, 0);
  LCD_PrintRow(1, F("Naming bank 0       "));
  delay(200);

  Write_Default_Patchname(MATRIX_1000, 1, 1);
  LCD_PrintRow(1, F("Naming bank 1       "));
  delay(200);

  for (bank = MATRIX_ROM_BANK_FIRST; bank < MATRIX_ROM_BANK_FIRST + MATRIX_ROM_BANK_COUNT; bank++)
  {
    for (patch = 0; patch < 100; patch++)
    {
      PatchFactory_LoadDisplayName(bank, patch, nameBytes);
      PATCH_UpdatePatchNameBytes(bank, patch, nameBytes);

      LCD_PrintRowBankPatch(1, bank, patch, F("Naming B"));
      delay(1);
    }
  }

  LCD_PrintRow(0, F("Factory names done  "));
  LCD_PrintRow(1, F("Tones unchanged     "));
  elapsedTime = 0;
}

/////////////////////////////////////////////////////////////////////////////
//
////////////////////////////////////////////////////////////////////////////
void Write_Default_Patchname(unsigned char device, unsigned char bank, unsigned char bankrequest)
{
  unsigned char j;
  unsigned char d, u;
  d = u = 0;

  // name indicating bank and patch "Patch000" using 8 characters, 100x iterative
  for (unsigned char i = 0; i < 100; i++)
  {
    // patchname is "BNKx: yz" from Matrix1000 (where x = bank number, y = dozen et z = units)
    dataPage[0] = 66; // 'B'
    dataPage[1] = 78; // 'N'
    dataPage[2] = 75; // 'K'
    dataPage[3] = bankrequest + 48;
    dataPage[4] = 58; // ':'
    dataPage[5] = 32; // ' '
    dataPage[6] = d + 48;
    dataPage[7] = u + 48;

    PATCH_BuildDefaultMetadataPage(dataPage);

    if (bank < 5)
      mem_1.writePage(i + (bank * 100), dataPage );
    else
      mem_3.writePage(i +  ((bank - 5) * 100), dataPage );

    // increment yz
    u++;
    if (u == 10)
    {
      d++;
      u = 0;
    }

    if (d == 10) d = 0;
  }
}
/////////////////////////////////////////////////////////////////////////////
// store in arduino mega EEPROM last bank and patch number used
////////////////////////////////////////////////////////////////////////////
void Store_LastBankPatch_to_EEPROM(unsigned char device, unsigned char bank, unsigned char patch)
{
#if DEBUG_inteeprom
  Serial.print(F("Store_LastBankPatch_to_EEPROM() / "));
  Serial.print(F("device= ")); ; Serial.print(device + 0x0a, HEX);
  Serial.print(" / bank = "); Serial.print(bank, DEC);
  Serial.print(F(" / patch = " )); Serial.println(patch, DEC);
#endif

  switch (device)
  {
    case MATRIX_DEVICE_A:
      EEPROM.update(EEPROM_LASTBANKA, bank);
      EEPROM.update(EEPROM_LASTPATCHA, patch);
      break;

    case MATRIX_DEVICE_B:
      EEPROM.update(EEPROM_LASTBANKB, bank);
      EEPROM.update(EEPROM_LASTPATCHB, patch);
      break;

    case MATRIX_DEVICE_C:
      EEPROM.update(EEPROM_LASTBANKC, bank);
      EEPROM.update(EEPROM_LASTPATCHC, patch);
      break;

    case MATRIX_DEVICE_D:
      EEPROM.update(EEPROM_LASTBANKD, bank);
      EEPROM.update(EEPROM_LASTPATCHD, patch);
      break;

    default:
      break;
  }

  EEPROM.update(EEPROM_DEVICE, device);

}

/////////////////////////////////////////////////////////////////////////////
// recall last bank and patch number used in arduino mega EEPROM
////////////////////////////////////////////////////////////////////////////
void Recall_LastBankPatch_from_EEPROM(unsigned char device)
{
  switch (device)
  {
    case MATRIX_DEVICE_A:
      uBank[device] = EEPROM.read(EEPROM_LASTBANKA);
      uPatch[device] = EEPROM.read(EEPROM_LASTPATCHA);
      break;

    case MATRIX_DEVICE_B:
      uBank[device] = EEPROM.read(EEPROM_LASTBANKB);
      uPatch[device] = EEPROM.read(EEPROM_LASTPATCHB);
      break;

    case MATRIX_DEVICE_C:
      uBank[device] = EEPROM.read(EEPROM_LASTBANKC);
      uPatch[device] = EEPROM.read(EEPROM_LASTPATCHC);
      break;

    case MATRIX_DEVICE_D:
      uBank[device] = EEPROM.read(EEPROM_LASTBANKD);
      uPatch[device] = EEPROM.read(EEPROM_LASTPATCHD);
      break;

    default:
      break;
  }

  //  device = EEPROM.read(EEPROM_DEVICE);

#if DEBUG_inteeprom
  switch (device)
  {
    case MATRIX_DEVICE_A:
      Serial.print(F("Recall_LastBankPatch_from_EEPROM() / MATRIX_DEVICE_A / device = ")); Serial.print(device + 0x0a, HEX);
      Serial.print(F(" / uBank[device] = ")); Serial.print(uBank[device], DEC); Serial.print(F(" / in EEPROM.addr=")); Serial.print(EEPROM_LASTBANKA, DEC);
      Serial.print(F(" / uPatch[device] = ")); Serial.print(uPatch[device], DEC); Serial.print(F(" / in EEPROM.addr=")); Serial.println(EEPROM_LASTPATCHA, DEC);
      break;

    case MATRIX_DEVICE_B:
      Serial.print(F("Recall_LastBankPatch_from_EEPROM() / MATRIX_DEVICE_B / device = ")); Serial.print(device + 0x0a, HEX);
      Serial.print(F(" / uBank[device] = ")); Serial.print(uBank[device], DEC); Serial.print(F(" / in EEPROM.addr=")); Serial.print(EEPROM_LASTBANKB, DEC);
      Serial.print(F(" / uPatch[device] = ")); Serial.print(uPatch[device], DEC); Serial.print(F(" / in EEPROM.addr=")); Serial.println(EEPROM_LASTPATCHB, DEC);
      break;

    case MATRIX_DEVICE_C:
      Serial.print(F("Recall_LastBankPatch_from_EEPROM() / MATRIX_DEVICE_C / device = ")); Serial.print(device + 0x0a, HEX);
      Serial.print(F(" / uBank[device] = ")); Serial.print(uBank[device], DEC); Serial.print(F(" / in EEPROM.addr=")); Serial.print(EEPROM_LASTBANKC, DEC);
      Serial.print(F(" / uPatch[device] = ")); Serial.print(uPatch[device], DEC); Serial.print(F(" / in EEPROM.addr=")); Serial.println(EEPROM_LASTPATCHC, DEC);
      break;

    case MATRIX_DEVICE_D:
      Serial.print(F("Recall_LastBankPatch_from_EEPROM() / MATRIX_DEVICE_D / device = ")); Serial.print(device + 0x0a, HEX);
      Serial.print(F(" / uBank[device] = ")); Serial.print(uBank[device], DEC); Serial.print(F(" / in EEPROM.addr=")); Serial.print(EEPROM_LASTBANKD, DEC);
      Serial.print(F(" / uPatch[device] = ")); Serial.print(uPatch[device], DEC); Serial.print(F(" / in EEPROM.addr=")); Serial.println(EEPROM_LASTPATCHD, DEC);
      break;

    default:
      break;
  }
  Serial.println();
#endif
}

/////////////////////////////////////////////////////////////////////////////
// Restore uBank/uPatch from internal EEPROM only (no bankstick I2C read).
/////////////////////////////////////////////////////////////////////////////
void PATCH_RecallSlot(unsigned char device)
{
  if (!Memo_DeviceIndexValid(device))
    return;
  Recall_LastBankPatch_from_EEPROM(device);
}

static const unsigned int FORMAT_REBOOT_MESSAGE_MS = 1800u;

static void FORMAT_finish_with_reboot(const __FlashStringHelper *row0,
                                      const __FlashStringHelper *row1)
{
  LCD_PrintRow(0, row0);
  LCD_PrintRow(1, row1);
  elapsedTime = 0;
  delay(FORMAT_REBOOT_MESSAGE_MS);
  software_Reboot();
}

/////////////////////////////////////////////////////////////////////////////
// clear or format 24LC512, Internal eeprom
/////////////////////////////////////////////////////////////////////////////
void FORMAT_Memory(unsigned char memory)
{
  MatrixMasters_CancelPending();
  LCD_Clear();

  switch (memory)
  {
    case 1:
      // set data
      for (unsigned char i = 0; i < 128; i++)
        dataPage[i] = 0xff; // data

      LCD_PrintRow(0, F("Erase bankstick     "));
      LCD_PrintRow(1, F("4 chips, 0xFF fill  "));
      elapsedTime = 0;

      // write 512 blank pages on 4 eeprom 24LC512
      for (unsigned int page = 0; page < 512; page++)
      {
        memo_lcd_progress_ext_page(page);

        mem_0.writePage(page, dataPage );
        mem_1.writePage(page, dataPage );
        mem_2.writePage(page, dataPage );
        mem_3.writePage(page, dataPage );

      }
#if DEBUG_eeprom
      Serial.println(F("FORMAT_Memory(1) / 512 pages extEEPROM x4 cleared"));
#endif
      FORMAT_finish_with_reboot(F("Bankstick erased    "), F("Rebooting           "));
      break;

    case 2:
      LCD_PrintRow(0, F("Erase int EEPROM    "));
      LCD_PrintRow(1, F("All addrs -> 0xFF   "));
      elapsedTime = 0;

      for (unsigned int addr = 0; addr < EEPROM.length(); addr++)
      {
        EEPROM.write(addr, 0xff);

        memo_lcd_progress_int_addr(addr);
      }
#if DEBUG_inteeprom
      Serial.println(F("FORMAT_Memory(2) / intEEPROM cleared"));
#endif
      MatrixMasters_Invalidate();
      FORMAT_finish_with_reboot(F("Int EEPROM erased   "), F("Rebooting           "));
      break;

    case 3:
      // write all pages of odd eeproms
      // data
      for (unsigned char i = 8; i < 134; i++)
        dataPage[i - 8] = pgm_read_byte_near(&DefaultEditBuffer[i]); // data of EditBuffer[device]

      // remaining bytes
      dataPage[126] = dataPage[127] = 0;

      LCD_PrintRow(0, F("Init tones 0-9      "));
      elapsedTime = 0;

      for (unsigned int page = 0; page < 512; page++)
      {
        memo_lcd_progress_ext_page(page);
#if DEBUG_eeprom
        Serial.print(F("INITIALISE TONE of "));
        Serial.print(F("ext.EEPROM page "));
        Serial.println(page, DEC);
#endif
        mem_0.writePage(page, dataPage );
        mem_2.writePage(page, dataPage );
      }

#if DEBUG_eeprom
      Serial.println(F("FORMAT_Memory(3) / 512 pages INITIALISE TONE finished"));
#endif

      LCD_PrintRow(0, F("Init bank labels    "));
      LCD_PrintRow(1, F("BNKx:yz per bank    "));

      for (unsigned char bankIndex = 0; bankIndex <= uBANK_MAX; bankIndex++)
      {
        lcd.setCursor(0, 1);
        lcd.print(F("Bank "));
        LCD_PrintBCD1(bankIndex);
        LCD_PadRow(1, 6);
        Write_Default_Patchname(MATRIX_1000, bankIndex, bankIndex);
      }
#if DEBUG_eeprom
      Serial.println(F("FORMAT_Memory(3) / metadata BNKx:yz per bank finished"));
#endif
      LCD_PrintRow(0, F("Init banks 0 to 9   "));
      LCD_PrintRow(1, F("Tone + metadata OK  "));
      elapsedTime = 0;
      MatrixMasters_Invalidate();
      break;

    case 4: // initialise eeprom http://www.locoduino.org/spip.php?article72
      LCD_PrintRow(0, F("Init Globals+Masters"));
      LCD_PrintRow(1, F("Sys config 0-47     "));
      elapsedTime = 0;

      for (unsigned int addr = 0; addr < 48; addr++)
      {
        EEPROM.write(addr, pgm_read_byte_near(&DefaultSystemConfig[addr]));

        memo_lcd_progress_int_addr(addr);
#if DEBUG_eeprom
        Serial.print(F("Default SYSCONFIG[] of "));
        Serial.print(F("int.EEPROM addr  "));
        Serial.println(addr, DEC);
#endif
      }
#if DEBUG_inteeprom
      Serial.println(F("FORMAT_Memory(4) / DefaultSystemConfig[] finished"));
#endif

      // fill the gap
      LCD_PrintRow(1, F("Clear config gap    "));

      for (unsigned int addr = 48; addr < 500; addr++)
      {
        EEPROM.write(addr, 0);

        memo_lcd_progress_int_addr(addr);
      }
#if DEBUG_inteeprom
      Serial.println(F("FORMAT_Memory(4) / gap[] finished"));
#endif

      // 2nd : default master parameters, start at addr 500
      LCD_PrintRow(1, F("Master params       "));

      for (unsigned int byteIndex = 0; byteIndex < MATRIX_MASTERS_SIZE; byteIndex++)
      {
        EEPROM.write(EEPROM_MATRIX_MASTERS + byteIndex,
                     pgm_read_byte_near(&defaultMatrixMasters[byteIndex]));

        memo_lcd_progress_int_addr(EEPROM_MATRIX_MASTERS + byteIndex);
#if DEBUG_eeprom
        Serial.print(F("defaultMatrixMasters[] -> int EEPROM "));
        Serial.println(EEPROM_MATRIX_MASTERS + byteIndex, DEC);
#endif
      }

#if DEBUG_inteeprom
      Serial.println(F("FORMAT_Memory(4) / defaultMatrixMasters[] finished"));
#endif

      MatrixMasters_LoadFromEeprom();
      MatrixMasters_Invalidate();

      // 3rd : the rest 'til the end
      LCD_PrintRow(1, F("Clear EEPROM tail   "));

      for (unsigned int addr = 672; addr < EEPROM.length(); addr++)
      {
        EEPROM.write(addr, 0);

        memo_lcd_progress_int_addr(addr);
      }
#if DEBUG_inteeprom
      Serial.println(F("FORMAT_Memory(4) / the rest 'til the end[] finished"));
#endif
      FORMAT_finish_with_reboot(F("Globals+Masters OK  "), F("Rebooting           "));
      break;

    case 5:
      FactoryPresetNames_WriteToBankstick();
      break;

    default:
      break;
  }
}

//////////////////////////////////////////////////////////////////
// Check internal eeproms has been formatted (legacy tail sentinel)
///////////////////////////////////////////////////////////////////
unsigned char Check_IntEEPROM_Format(void)
{
  if ((EEPROM.read(EEPROM.length() - 1) != 0)
      && (EEPROM.read(EEPROM.length() - 2) != 0)
      && (EEPROM.read(EEPROM.length() - 3) != 0))
  {
#if DEBUG_inteeprom
    Serial.println(F("Check_IntEEPROM_Format()/ missmatch !"));
#endif
    return 1;
  }
#if DEBUG_inteeprom
  Serial.println(F("Check_IntEEPROM_Format()/ match !"));
#endif
  return 0;
}

static unsigned char intEepromLegacyTailIsZero(void)
{
  return (EEPROM.read(EEPROM.length() - 1) == 0
          && EEPROM.read(EEPROM.length() - 2) == 0
          && EEPROM.read(EEPROM.length() - 3) == 0);
}

/* Boot auto-Glob only when EEPROM is clearly virgin; ambiguous content is left alone. */
unsigned char IntEepromNeedsFactoryInit(void)
{
  unsigned char coreMirrorMarker = EEPROM.read(EEPROM_CORE_MIRROR_MARKER);
  unsigned char midiChannel = EEPROM.read(EEPROM_MIDI_CHANNEL);

  if (coreMirrorMarker == CORE_MIRROR_EEPROM_MARKER)
    return 0;

  if (midiChannel >= 1 && midiChannel <= 16)
    return 0;

  if (intEepromLegacyTailIsZero())
    return 0;

  /* Erased AVR EEPROM (0xFF) or legacy FORMAT_Memory tail + zero markers. */
  if (coreMirrorMarker == 0xFF && midiChannel == 0xFF)
    return 1;

  if (Check_IntEEPROM_Format()
      && coreMirrorMarker == 0x00
      && midiChannel == 0x00)
    return 1;

  return 0;
}

//////////////////////////////////////////////////////////////////
// Check external 24xx512 eeproms have been formatted
///////////////////////////////////////////////////////////////////
unsigned char Check_ExtEEPROM_Format(unsigned char eeprom)
{
  unsigned char check_ = 0;

  switch (eeprom)
  {
    case 0:
      Serial.print(F("mem_0 / "));
      mem_0.readPage(511, dataPage);
      break;

    case 2:
      Serial.print(F("mem_2 / "));
      mem_2.readPage(511, dataPage);
      break;

    default:
      break;
  }

  for (unsigned char i = 8; i < 134; ++i)
  {
    if (dataPage[i - 8] != pgm_read_byte_near(&DefaultEditBuffer[i]))
    {
      ++check_;
    }
  }

  if (check_)
  {
    Serial.println(F("Check_ExtEEPROM_Format() / missmatch !"));
  }
  else
    Serial.println(F("Check_ExtEEPROM_Format() / match !"));

  return check_;
}



///////////////////////////////////////////////////////////////////////////
// This function loads the tone name (8 characters) from EEPROM && print it on the integrated display
///////////////////////////////////////////////////////////////////////////
unsigned char ToneName_Load(unsigned char bank, unsigned char patch)
{
  unsigned char i;

  // offset page = patch + 100 x bank, car il y a 100 patch par bank
  if (bank < 5)
    mem_1.readPage(patch + (bank * 100), dataPage); // mem2 page addr = 0 ... 511
  else
    mem_3.readPage(patch + ((bank - 5) * 100), dataPage);

  for (i = 0; i < 8; i++)
    ToneName[i] = dataPage[i]; // name of tone

  if (PatchNameBytesInvalid(ToneName))
    DefaultPatchName_Format(bank, patch, ToneName);

  // compatibility
  for (i = 0; i < 8; i++) {
    if (ToneName[i] < 0x20) // cf ASCII tables
      ToneName[i] = ToneName[i] + 0x40; // +64 (0x40) compatible with Matrix 1000 patch names
    else
      ToneName[i] = ToneName[i];
  }

#if DEBUG_eeprom
  Serial.print(F("ToneName #")); Serial.print(patch + (bank * 100), DEC); Serial.print(F(" is "));
  for (i = 0; i < 8; i++)
    Serial.write(ToneName[i]);
  Serial.println();
#endif

   // print the name on the display top right corner :
   
//  //(does not work / T.Heckmann request 15 Aug 2021)
//  lcd.setCursor(12, 0); // 12,0
//  for (i = 0; i < 8; i++)  LCD_PrintChar(ToneName[i]);

  return 1;

}
