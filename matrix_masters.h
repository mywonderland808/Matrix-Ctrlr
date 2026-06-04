#ifndef matrix_masters_h
#define matrix_masters_h

#include "define.h"

/* Matrix-1000 master block (SysEx cmd 0x03); not Ctrlr CFG globals (MIDI_CHANNEL, zones, etc.).
   EEPROM_MATRIX_MASTERS / MATRIX_MASTERS_SIZE are in define.h. */

#define MATRIX_MASTERS_SYSEX_SIZE       351 /* F0..F7 OUT from Ctrlr (172 B RAM → 344 nibbles) */
/* Wire IN: 351 B = 172 packed B (factory capture in chaosmatrix.ino); 355 B = 174 packed B on some
   M1000 units (2 extra nibbles before chk). RAM/EEPROM stay MATRIX_MASTERS_SIZE (172); import uses
   first 172 B, checksum spans full wire packed count. Manual “352” often counts without F0. */
#define MATRIX_MASTERS_SYSEX_WIRE_MIN   351
#define MATRIX_MASTERS_SYSEX_WIRE_MAX   355
#define MATRIX_MASTERS_SYSEX_WIRE_PACKED_MAX 174
#define MATRIX_MASTERS_SYSEX_HDR_LEN    5
#define MATRIX_MASTERS_SYSEX_MFG        0x10
#define MATRIX_MASTERS_SYSEX_DEVICE     0x06
#define MATRIX_MASTERS_SYSEX_CMD        0x03
#define MATRIX_MASTERS_SYSEX_VERSION    0x03
#define MATRIX_MASTERS_SYSEX_CHK_IDX    (MATRIX_MASTERS_SYSEX_HDR_LEN + (2 * MATRIX_MASTERS_SIZE))
#define MATRIX_MASTERS_SYSEX_END_IDX    (MATRIX_MASTERS_SYSEX_CHK_IDX + 1)

#define MATRIX_MASTERS_CAPTURE_TIMEOUT_MS 5000u

/* Byte indices in matrixMastersRam[] (M1000 master map; CFG MST pages 12–16 in ui_cfg.ino). */
#define MATRIX_MASTER_IDX_VIB_SPEED         1
#define MATRIX_MASTER_IDX_VIB_SPEED_MOD_SRC 2
#define MATRIX_MASTER_IDX_VIB_SPEED_MOD_AMT 3
#define MATRIX_MASTER_IDX_VIB_WAVEFORM      4
#define MATRIX_MASTER_IDX_VIB_AMP           5
#define MATRIX_MASTER_IDX_VIB_AMP_MOD_SRC   6
#define MATRIX_MASTER_IDX_VIB_AMP_MOD_AMT   7
#define MATRIX_MASTER_IDX_MASTER_TUNE         8
#define MATRIX_MASTER_IDX_MASTER_TRANSPOSE   34
#define MATRIX_MASTER_IDX_MIDI_CHANNEL      11
#define MATRIX_MASTER_IDX_MIDI_OMNI         12
#define MATRIX_MASTER_IDX_MIDI_CONTROLLERS  13
#define MATRIX_MASTER_IDX_MIDI_PATCH_CHG    14
#define MATRIX_MASTER_IDX_PEDAL1_CC         17
#define MATRIX_MASTER_IDX_PEDAL2_CC         18
#define MATRIX_MASTER_IDX_LEVER2_CC         19
#define MATRIX_MASTER_IDX_LEVER3_CC         20
#define MATRIX_MASTER_IDX_BEND_RANGE        164
#define MATRIX_MASTER_IDX_BANK_LOCK         165
#define MATRIX_MASTER_IDX_GROUP_NUM_UNITS   166 /* 1 = group off; 2..6 = units in group (M1000 OM) */
#define MATRIX_MASTER_IDX_GROUP_UNIT_NUMBER 167 /* 0 = master; 1..15 = slave ID (Ext Func 5 → G00..G15) */
#define MATRIX_MASTER_IDX_GROUP_MODE_ENABLE 168 /* MSB only: 0x80 = group on */
#define MATRIX_MASTER_IDX_UNISON_ENABLE     169
#define MATRIX_MASTER_IDX_VOLUME_INVERT     170

/* M1000 packed 6-bit signed globals (0 = center); UI clamps match front-panel ranges. */
#define MATRIX_MASTERS_TUNE_MAX_ABS         31
#define MATRIX_MASTERS_TRANSPOSE_MAX_ABS    24
#define MATRIX_MASTERS_BEND_MIN             1 /* M1000 front panel / master byte 164 */
#define MATRIX_MASTERS_BEND_DEFAULT         2 /* M1000 ROM default (semitones) */
#define MATRIX_MASTERS_BEND_MAX             24
#define MATRIX_MASTERS_GROUP_UNITS_OFF      1
#define MATRIX_MASTERS_GROUP_UNITS_MIN      2
#define MATRIX_MASTERS_GROUP_UNITS_MAX      6
#define MATRIX_MASTERS_GROUP_UNIT_MAX       15 /* M1000 Ext Func 5 display G00..G15 */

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
bool MatrixMasters_TryImportPackedSysex(const byte *packedSysex, bool validateChecksum);
/* Port A / Core IN: F0..F7 wire 351–355 B; packed 172–174 B; 7-bit chk at length-2. */
bool MatrixMasters_TryImportIncomingSysex(const byte *sysex, unsigned int length, bool validateChecksum,
                                          bool persistToEeprom);
void MatrixMasters_CancelPending(void);
void MatrixMasters_OnImported(void);
void MatrixMasters_SendToInterface(unsigned char interface);
void MatrixMasters_SendFactoryDefaultsToInterface(unsigned char interface);

bool MatrixMasters_IsCfgMstPage(unsigned char softPage);
bool MatrixMasters_TryEnterFromCfgHub(void);
void MatrixMasters_ExitToCfgHub(void);
void MatrixMasters_MarkEditsDirty(void);
void MatrixMasters_SanitizeRam(void);
void MatrixMasters_RequestCaptureOnPortA(void);
void MatrixMasters_HandleDawRequest(void);
void MatrixMasters_PollCapture(void);
void MatrixMasters_ShowCaptureStatus(const __FlashStringHelper *row1);
#if DEBUG_master
void MatrixMasters_DebugAnalyzeWireFrame(const __FlashStringHelper *tag, const byte *sysex, unsigned int length);
#endif
/* Immediate EEPROM + port-A SysEx (DMP/template paths; CFG MST uses exit SND instead). */
void MatrixMasters_CommitEdits(bool showPortAStatus);
void MatrixMasters_SendToPortA(void);
void MatrixMasters_SyncToAllMatrix1000Ports(void);
void MatrixMasters_ApplyTemplateToPortA(void);

int MatrixMasters_Packed6ToSigned(unsigned char packedByte);
unsigned char MatrixMasters_SignedToPacked6(int signedValue);
unsigned char MatrixMasters_DecodeMsbOnlyFlag(unsigned char rawByte);
unsigned char MatrixMasters_EncodeMsbOnlyFlag(unsigned char enabled);

#endif
