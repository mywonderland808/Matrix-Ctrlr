#ifndef FACTORY_PATCH_H
#define FACTORY_PATCH_H

#include <Arduino.h>

/* Matrix-1000 factory ROM is banks 2-9; banks 0-1 are user RAM (no factory name table). */
#define MATRIX_ROM_BANK_FIRST 2
#define MATRIX_ROM_BANK_COUNT 8

extern const char PatchNames_ROM[MATRIX_ROM_BANK_COUNT][100][9] PROGMEM;

bool Matrix_IsRomBank(unsigned char bank);
bool PatchNameBytesInvalid(const unsigned char nameBytes[8]);
void DefaultPatchName_Format(unsigned char bank, unsigned char patch, unsigned char dest[8]);
void PatchFactory_LoadDisplayName(unsigned char bank, unsigned char patch, unsigned char dest[8]);
void ToneName_LoadForDisplay(unsigned char bank, unsigned char patch);

#endif
