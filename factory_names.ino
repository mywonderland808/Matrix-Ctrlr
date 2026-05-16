#include "factory_patch.h"
#include "device.h"
#include "memo.h"
#include "softpanel.h"

extern byte Alt;

bool Matrix_IsRomBank(unsigned char bank)
{
  return (matrix_model != MATRIX_6) && (bank >= MATRIX_ROM_BANK_FIRST);
}

bool PatchNameBytesInvalid(const unsigned char nameBytes[8])
{
  unsigned char i;
  bool allFf = true;
  bool allZero = true;

  for (i = 0; i < 8; i++)
  {
    if (nameBytes[i] != 0xff)
      allFf = false;
    if (nameBytes[i] != 0x00)
      allZero = false;
  }
  return allFf || allZero;
}

void DefaultPatchName_Format(unsigned char bank, unsigned char patch, unsigned char dest[8])
{
  unsigned char d = patch / 10;
  unsigned char u = patch % 10;

  dest[0] = 66; /* B */
  dest[1] = 78; /* N */
  dest[2] = 75; /* K */
  dest[3] = bank + 48;
  dest[4] = 58; /* : */
  dest[5] = 32; /* space */
  dest[6] = d + 48;
  dest[7] = u + 48;
}

void PatchFactory_LoadDisplayName(unsigned char bank, unsigned char patch, unsigned char dest[8])
{
  unsigned char romBankIndex;
  unsigned char i;

  if (!Matrix_IsRomBank(bank) || patch > 99)
  {
    DefaultPatchName_Format(bank, patch, dest);
    return;
  }

  romBankIndex = bank - MATRIX_ROM_BANK_FIRST;
  for (i = 0; i < 8; i++)
    dest[i] = pgm_read_byte(&PatchNames_ROM[romBankIndex][patch][i]);
}

void ToneName_LoadForDisplay(unsigned char bank, unsigned char patch)
{
  unsigned char i;

  if (matrix_model != MATRIX_6 && bank >= MATRIX_ROM_BANK_FIRST && Alt != 0)
  {
    PatchFactory_LoadDisplayName(bank, patch, ToneName);
    for (i = 0; i < 8; i++)
    {
      if (ToneName[i] < 0x20)
        ToneName[i] = ToneName[i] + 0x40;
    }
    return;
  }

  ToneName_Load(bank, patch);
}
