/*
    memo.h


    Created by Julien VOIRIN on 07/02/11. on midibox plateform
    Copyright 2011 __MyCompanyName__. All rights reserved.

*/
#ifndef MEMO_H
#define MEMO_H

//#include "main.h"
//#include <cmios.h>

/////////////////////////////////////////////////////////////////////////////
// Exported variables
/////////////////////////////////////////////////////////////////////////////
extern unsigned char ToneName[8];

/////////////////////////////////////////////////////////////////////////////
// global definitions
/////////////////////////////////////////////////////////////////////////////
#define BITING 0
#define PAGING 1

/////////////////////////////////////////////////////////////////////////////
// Type definitions
/////////////////////////////////////////////////////////////////////////////

/////////////////////////////////////////////////////////////////////////////
// Prototypes
/////////////////////////////////////////////////////////////////////////////

void Memo_ClampBankPatch(unsigned char *bank, unsigned char *patch);
unsigned char Memo_DeviceIndexValid(unsigned char device);

//unsigned char PATCH_ReadByte(unsigned char addr);
//void PATCH_WriteByte(unsigned char addr, unsigned char biite);

unsigned char PATCH_Load(unsigned char bank, unsigned char patch);
unsigned char PATCH_Store(unsigned char bank, unsigned char patch, bool fast);

extern void Read_Patch_From_BS(unsigned char device, unsigned char bank, unsigned char patch);
extern void Write_Patch_To_BS(unsigned char device, unsigned char bank, unsigned char patch);
extern void Write_Bank_To_BS(unsigned char device, unsigned char bank, unsigned char patch);

#define MEMO_BS_WRITE_FULL 0u /* PATCH_Store: tone + metadata page */
#define MEMO_BS_WRITE_META 1u /* bank GET: tone page + metadata only */

typedef struct
{
  unsigned char device;
  unsigned char bank;
  unsigned char patch;
  unsigned char writeMode;
  unsigned char editBuffer[134];
  unsigned char unisonDetune;
  unsigned char arpParams[20];
  unsigned char seq[32][2];
} MemoWritePending;

void Memo_QueueBankstickWrite(unsigned char device, unsigned char bank, unsigned char patch,
                              unsigned char writeMode);
void Memo_ServicePendingBankstickWrite(void);
extern void Store_LastBankPatch_to_EEPROM(unsigned char device, unsigned char bank, unsigned char patch);
extern void Recall_LastBankPatch_from_EEPROM(unsigned char device);

extern void PATCH_RecallSlot(unsigned char device);
extern unsigned char ToneName_Load(unsigned char bank, unsigned char patch);

/* Bankstick helpers (hostlink + FORMAT). */
void PATCH_BuildDefaultMetadataPage(const unsigned char nameBytes[8]);
void PATCH_StoreTonePage(unsigned char bank, unsigned char patch, const unsigned char toneBytes126[126]);
void PATCH_StoreHostImportPage(unsigned char bank, unsigned char patch, const unsigned char voiceBytes134[134]);
void PATCH_UpdatePatchNameBytes(unsigned char bank, unsigned char patch, const unsigned char nameBytes[8]);

/* FORMAT Fac (optional): ROM catalog names on banks 2-9; tones unchanged. */
void FactoryPresetNames_WriteToBankstick(void);

/* True only for erased / never-initialized int EEPROM (safe for boot FORMAT_Memory(4)). */
unsigned char IntEepromNeedsFactoryInit(void);
unsigned char Check_IntEEPROM_Format(void);
//extern void Clear_BS(unsigned char bankstick);



#endif
