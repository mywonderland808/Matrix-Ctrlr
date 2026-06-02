#ifndef matrix_masters_h
#define matrix_masters_h

#include "define.h"

/* Matrix-1000 master block (SysEx cmd 0x03); not Ctrlr CFG globals (MIDI_CHANNEL, zones, etc.).
   EEPROM_MATRIX_MASTERS / MATRIX_MASTERS_SIZE are in define.h. */

#define MATRIX_MASTERS_SYSEX_SIZE       351
#define MATRIX_MASTERS_SYSEX_HDR_LEN    5
#define MATRIX_MASTERS_SYSEX_MFG        0x10
#define MATRIX_MASTERS_SYSEX_DEVICE     0x06
#define MATRIX_MASTERS_SYSEX_CMD        0x03
#define MATRIX_MASTERS_SYSEX_VERSION    0x03
#define MATRIX_MASTERS_SYSEX_CHK_IDX    (MATRIX_MASTERS_SYSEX_HDR_LEN + (2 * MATRIX_MASTERS_SIZE))
#define MATRIX_MASTERS_SYSEX_END_IDX    (MATRIX_MASTERS_SYSEX_CHK_IDX + 1)

#define MATRIX_MASTERS_CAPTURE_TIMEOUT_MS 3000u

/* Byte indices in matrixMastersRam[] (M1000 master map; CFG MST pages 11–14 in ui_cfg.ino). */
#define MATRIX_MASTER_IDX_VIB_SPEED         1
#define MATRIX_MASTER_IDX_VIB_SPEED_MOD_SRC 2
#define MATRIX_MASTER_IDX_VIB_SPEED_MOD_AMT 3
#define MATRIX_MASTER_IDX_VIB_WAVEFORM      4
#define MATRIX_MASTER_IDX_VIB_AMP           5
#define MATRIX_MASTER_IDX_VIB_AMP_MOD_SRC   6
#define MATRIX_MASTER_IDX_VIB_AMP_MOD_AMT   7
#define MATRIX_MASTER_IDX_MIDI_CHANNEL      11
#define MATRIX_MASTER_IDX_MIDI_OMNI         12
#define MATRIX_MASTER_IDX_MIDI_CONTROLLERS  13
#define MATRIX_MASTER_IDX_MIDI_PATCH_CHG    14
#define MATRIX_MASTER_IDX_PEDAL1_CC         17
#define MATRIX_MASTER_IDX_PEDAL2_CC         18
#define MATRIX_MASTER_IDX_LEVER2_CC         19
#define MATRIX_MASTER_IDX_LEVER3_CC         20
#define MATRIX_MASTER_IDX_BEND_RANGE        164

extern unsigned char matrixMastersRam[MATRIX_MASTERS_SIZE];
extern const unsigned char defaultMatrixMasters[MATRIX_MASTERS_SIZE] PROGMEM;

extern bool matrixMastersValid;
extern bool matrixMastersCapturePending;
extern bool matrixMastersDawProxyPending;

void MatrixMasters_BootInit(void);
void MatrixMasters_InitFromDefaults(void);
void MatrixMasters_Invalidate(void);
void MatrixMasters_LoadFromEeprom(void);
void MatrixMasters_StoreToEeprom(void);
bool MatrixMasters_IsValid(void);
bool MatrixMasters_CanAccessMenu(void);

bool MatrixMasters_ValidatePackedSysex(const byte *packedSysex);
bool MatrixMasters_TryImportPackedSysex(const byte *packedSysex);
void MatrixMasters_CancelPending(void);
void MatrixMasters_OnImported(void);
void MatrixMasters_SendToInterface(unsigned char interface);
void MatrixMasters_SendFactoryDefaultsToInterface(unsigned char interface);

bool MatrixMasters_TryEnterFromCfgHub(void);
void MatrixMasters_RequestCaptureOnPortA(void);
void MatrixMasters_HandleDawRequest(void);
void MatrixMasters_PollCapture(void);
/* Persist RAM and push SysEx to port A; optional row-1 status (encoder edits stay quiet). */
void MatrixMasters_CommitEdits(bool showPortAStatus);
void MatrixMasters_SendToPortA(void);
void MatrixMasters_SyncToAllMatrix1000Ports(void);
void MatrixMasters_ApplyTemplateToPortA(void);

#endif
