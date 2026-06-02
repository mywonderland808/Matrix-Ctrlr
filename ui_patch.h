#ifndef ui_patch_h
#define ui_patch_h

extern unsigned char uBank[4];
extern unsigned char uPatch[4];

extern unsigned char ProgramNumberReq;
extern unsigned char BankNumberReq;

extern unsigned char BankNumberDump;

void UI_Display_Patch(void);
void UI_Handle_Patch(void);
void UI_Patch_PollScrollPreview(void);
void UI_Patch_SyncScrollSlotsFromLoaded(void);
void UI_Patch_CancelBrowsePreview(void);

/* True when EditBuffer[device] is treated as authoritative for the shown uBank/uPatch (boot load, GET/SND merge, etc.). */
bool UI_Patch_RamSyncedWithDisplayedSlot(void);
void UI_Patch_MarkRamSyncedWithDisplayedSlot(unsigned char matrix_device);
void UI_Patch_InvalidateRamSlotSync(unsigned char matrix_device);
void UI_Patch_RefreshDisplayName(void);
void UI_Patch_RedrawPage1Row0(void);

#endif
