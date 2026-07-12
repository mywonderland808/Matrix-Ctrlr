//#include <cmios.h>
#include "chaosmatrix.h"
#include "softpanel.h"
#include "din.h"
#include "lcd.h"
#include "memo.h"
#include "Midi.h"
#include "ui_matrix.h"
#include "device.h"
#include "define.h"
#include "matrix_masters.h"
#include "ui_cfg.h"
#include "ui_filter.h"
#include "oner.h"
#include "Display.h"
#include "ui_arp.h"
#include "swing.h"
#include <uClock.h>

/* PROGMEM labels for vibrato LFO wave (VIB page, row 1). */
const char VIB_Waves_Name0[] PROGMEM = {"Tri"};
const char VIB_Waves_Name1[] PROGMEM = {"Up "};
const char VIB_Waves_Name2[] PROGMEM = {"Dn "};
const char VIB_Waves_Name3[] PROGMEM = {"Sqr"};
const char VIB_Waves_Name4[] PROGMEM = {"Rnd"};
const char VIB_Waves_Name5[] PROGMEM = {"Noi"};

/* DUMP Mst: two-tap KEY4 when matrixMastersValid is false. */
static bool dumpMstSendDefaultsArmed;

static void cfg_zone_show_overlap_rejected(void)
{
  lcd.setCursor(0, 1);
  lcd.print(F("Overlap! same rCH "));
  elapsedTime = 0;
}

/* Trial-edit one ZONE field by the current encoder delta; commit only if no rCH + Lo..Hi clash with
   another zone. Field is passed explicitly so the same logic serves the full editor (SOFT_PAGE22)
   and the zone quick page (SOFT_PAGE24), where LO/HI sit on different soft keys. */
static bool cfg_zone_commit_field(unsigned char zone, unsigned char field, unsigned char maxval)
{
  unsigned char trial[5];

  if (SoftPanel.EncoderValue == 0 || zone > ZONED)
    return true;

  for (unsigned char f = 0; f < 5; ++f)
    trial[f] = ZONE[zone][f];

  if (!SetEncoderValue(&trial[field], maxval))
    return true;
  if ((field == Z_RCH || field == Z_TCH) && trial[field] == 0)
    trial[field] = 1; // channels are 1..16

  if (!ZONE_TryCommitRow(zone, trial))
  {
    cfg_zone_show_overlap_rejected();
    return false;
  }
  return true;
}

/* Zone editor (SOFT_PAGE22): map the armed soft key K1..K5 to its zone field. */
static bool cfg_zone_apply_encoder_edit(unsigned char zone)
{
  switch (SoftPanel.EditButton)
  {
    case Edit1: return cfg_zone_commit_field(zone, Z_LOW, 127);
    case Edit2: return cfg_zone_commit_field(zone, Z_HIGH, 127);
    case Edit3: return cfg_zone_commit_field(zone, Z_RCH, 16);
    case Edit4: return cfg_zone_commit_field(zone, Z_TCH, 16);
    case Edit5: return cfg_zone_commit_field(zone, Z_TRANSPOSE, 10);
    default: return true;
  }
}

const char * const VIB_Waves_Name[] PROGMEM = {
  VIB_Waves_Name0,
  VIB_Waves_Name1,
  VIB_Waves_Name2,
  VIB_Waves_Name3,
  VIB_Waves_Name4,
  VIB_Waves_Name5
};

/* PROGMEM: speed modulation source options. */
const char VIB_Speed_By0[] PROGMEM = {"OFF"};
const char VIB_Speed_By1[] PROGMEM = {"Lv2"};
const char VIB_Speed_By2[] PROGMEM = {"Pd1"};

const char * const VIB_Speed_By[] PROGMEM = {
  VIB_Speed_By0,
  VIB_Speed_By1,
  VIB_Speed_By2
};

/* PROGMEM: amplitude modulation source options. */
const char VIB_Amp_By0[] PROGMEM = {"OFF"};
const char VIB_Amp_By1[] PROGMEM = {"Lv2"};
const char VIB_Amp_By2[] PROGMEM = {"Pd1"};

const char * const VIB_Amp_By[] PROGMEM = {
  VIB_Amp_By0,
  VIB_Amp_By1,
  VIB_Amp_By2
};

/* CFG: Patch + Edit LEDs off, CFG on. Leaves ARP and soft-key row untouched so armed-column LEDs can persist. */
static void cfg_leds_patch_edit_cfg_on_only(void)
{
  DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);
  DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);
  DOUT_PinSet1(DIN_ConfigMap[DIN_CFG].dout_pin);
}

/* Clears soft-key LED row; optionally turns ARP mode LED off (e.g. DEV/DUMP leaves Patch visible). */
static void cfg_prepare_cfg_display(unsigned char zero_arp_side_led)
{
  cfg_leds_patch_edit_cfg_on_only();
  if (zero_arp_side_led)
    DOUT_PinSet0(DIN_ConfigMap[DIN_ARP].dout_pin);
  DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);
}

static void cfg_lcd_blank_row(unsigned char row)
{
  lcd.setCursor(0, row);
  lcd.print(F("                    "));
}

static void cfg_filter_ratio_wrap_and_store(int value)
{
  while (value < 1)
    value += 9;
  while (value > 9)
    value -= 9;
  filter_ratio = (unsigned char)value;
  EEPROM.update(EEPROM_FILTER_RATIO, filter_ratio);
}

/* INTCLK pair phase and Trg/mTg defer must not survive a clock-source change. */
static void cfg_systm_clock_apply(void)
{
  Swing_ResetBeatPhase();
}

static void cfg_systm_clock_advance(void)
{
  ++systmClock;
  if (systmClock > MTRGCLK)
    systmClock = INTCLK;
  cfg_systm_clock_apply();
}

static void cfg_systm_clock_retreat(void)
{
  if (systmClock == INTCLK)
    systmClock = MTRGCLK;
  else
    --systmClock;
  cfg_systm_clock_apply();
}

/* Clock-source tag at the cursor. INT uClock; Mid UART F8; s24 jack; Trg gate; mTg; Sys legacy; ??? unknown. */
static void cfg_lcd_print_systm_clock_tag(void)
{
  switch (systmClock)
  {
    case INTCLK: lcd.print(F("INT")); break;
    case MIDCLK: lcd.print(F("Mid")); break;
    case S24CLK: lcd.print(F("s24")); break;
    case TRGCLK: lcd.print(F("Trg")); break;
    case MTRGCLK: lcd.print(F("mTg")); break;
    case SYSCLK: lcd.print(F("Sys")); break;
    default: lcd.print(F("???")); break;
  }
}

static void cfg_ui_zone_step(signed char delta)
{
  int zoneIndex = (int)ui_Zone + (int)delta;
  if (zoneIndex < 0)
    zoneIndex = 0;
  if (zoneIndex > 3)
    zoneIndex = 3;
  ui_Zone = (unsigned char)zoneIndex;
}

static void cfg_persist_systm_clock(void)
{
  EEPROM.update(EEPROM_SYS_CLK, systmClock);
}

static void cfg_core_mirror_toggle(unsigned char single_bit_mask)
{
  coreMirrorFlags ^= single_bit_mask;
  coreMirrorFlags &= CORE_MIRROR_ALL;
  EEPROM.update(EEPROM_CORE_MIRROR, coreMirrorFlags);
  /* Keep the arp/seq engine bool in sync with the N2D mirror bit (harmless for ECC/P2D toggles). */
  arp_send_notes = (coreMirrorFlags & CORE_MIRROR_ARPSEQ_NOTES) != 0;
}

static void cfg_masters_commit_after_edit(void)
{
  if (matrixMastersCapturePending)
    return;
  MatrixMasters_MarkEditsDirty();
}

static void cfg_masters_exit_to_hub(void)
{
  MatrixMasters_ExitToCfgHub();
  SoftPanel.Page = SOFT_PAGE1;
  SoftPanel.EditButton = Edit0;
  SoftPanel.IsNewPage = 0;
  app_flags.Display_DIN_Req = 1;
}

static char cfg_masters_apply_signed6_edit(unsigned char *packedByte, int maxAbs)
{
  if (SoftPanel.EncoderValue == 0)
    return 0;

  int signedValue = MatrixMasters_Packed6ToSigned(*packedByte);
  signedValue += (int)SoftPanel.EncoderValue;
  if (signedValue > maxAbs)
    signedValue = maxAbs;
  if (signedValue < -maxAbs)
    signedValue = -maxAbs;

  unsigned char packedValue = MatrixMasters_SignedToPacked6(signedValue);
  if (packedValue == *packedByte)
    return 0;
  *packedByte = packedValue;
  return 1;
}

static void cfg_masters_lcd_onoff(unsigned char enabled)
{
  LCD_PrintOnOff(enabled != 0);
}

static void cfg_masters_toggle_flag(unsigned char masterIndex)
{
  if (matrixMastersCapturePending)
    return;
  matrixMastersRam[masterIndex] = (matrixMastersRam[masterIndex] != 0) ? 0 : 1;
  cfg_masters_commit_after_edit();
}

static char cfg_masters_apply_bend_edit(void)
{
  if (SoftPanel.EncoderValue == 0)
    return 0;

  unsigned char *bendByte = &matrixMastersRam[MATRIX_MASTER_IDX_BEND_RANGE];
  if (*bendByte < MATRIX_MASTERS_BEND_MIN || *bendByte > MATRIX_MASTERS_BEND_MAX)
    *bendByte = MATRIX_MASTERS_BEND_DEFAULT;

  int bendValue = (int)(*bendByte) + (int)SoftPanel.EncoderValue;
  if (bendValue < MATRIX_MASTERS_BEND_MIN)
    bendValue = MATRIX_MASTERS_BEND_MIN;
  if (bendValue > MATRIX_MASTERS_BEND_MAX)
    bendValue = MATRIX_MASTERS_BEND_MAX;
  if ((unsigned char)bendValue == *bendByte)
    return 0;
  *bendByte = (unsigned char)bendValue;
  return 1;
}

/* Row-1 temp overlay while elapsedTime <= interval (capture / status messages). */
static unsigned char cfg_masters_row1_temp_overlay(void)
{
  return UI_TempMessageActive() ? 1 : 0;
}

/* Full clear wipes row-1 temp text (GET OK / SND); blank row 0 only while temp is active. */
static void cfg_masters_begin_page_draw(void)
{
  if (!SoftPanel.IsNewPage)
    return;
  if (UI_TempMessageActive())
    cfg_lcd_blank_row(0);
  else
    LCD_Clear();
}

static void cfg_dump_mst_disarm(void)
{
  dumpMstSendDefaultsArmed = false;
}

void UI_Cfg_DisarmDumpMst(void)
{
  cfg_dump_mst_disarm();
}

static void cfg_dump_mst_show_capture_required(void)
{
  dumpMstSendDefaultsArmed = true;
  LCD_PrintRow(0, F("Masters not captured"));
  LCD_PrintTempRow(1, F("KEY4 -> Init MST @A"));
  elapsedTime = 0;
}

static void cfg_dump_mst_handle_key4(void)
{
  if (!MatrixMasters_CanAccessMenu())
  {
    LCD_PrintTempRow(1, F("No M1000 on port A"));
    elapsedTime = 0;
    return;
  }

  if (MatrixMasters_IsValid())
  {
    cfg_dump_mst_disarm();
    MatrixMasters_SyncToAllMatrix1000Ports();
    SoftPanel_AckSoftKeyActivity();
  }
  else if (dumpMstSendDefaultsArmed)
  {
    cfg_dump_mst_disarm();
    MatrixMasters_ApplyTemplateToPortA();
    SoftPanel_AckSoftKeyActivity();
  }
  else
    cfg_dump_mst_show_capture_required();
}

/* FORMAT page: destructive erase only with Shift held. */
static unsigned char cfg_require_shift_for_format(const __FlashStringHelper *shiftHint)
{
  if (Shift)
    return 1;
  LCD_PrintTempRow(1, shiftHint);
  elapsedTime = 0;
  return 0;
}

void UI_Cfg_FlushOnExitCfg(unsigned char page)
{
  switch (page)
  {
    case SOFT_PAGE2:
      /* Basics: CH + CLK persist on nav/exit (AdF filter_ratio and Enc dir persist live on change). */
      EEPROM.update(EEPROM_MIDI_CHANNEL, MIDI_CHANNEL);
      EEPROM.update(EEPROM_SYS_CLK, systmClock);
      break;
    case SOFT_PAGE24:
      /* Zone quick page now edits LO/HI: persist the zone config on exit. */
      ZONE_SaveIfValid();
      break;
    case SOFT_PAGE22:
      ZONE_SaveIfValid();
      break;
    case SOFT_PAGE3:
      /* Mirror/routing toggles (XCC/ECC/P2D/N2D) persist live on each toggle; nothing pending. */
      break;
    case SOFT_PAGE12:
    case SOFT_PAGE13:
    case SOFT_PAGE14:
    case SOFT_PAGE15:
    case SOFT_PAGE16:
      MatrixMasters_ExitToCfgHub();
      break;
    case SOFT_PAGE5:
      dumpMstSendDefaultsArmed = false;
      break;
    default:
      break;
  }
}

/////////////////////////////////////////////////////////////////////////////
// CFG LCD layout (20×2): five soft keys; columns 1, 6, 10, 14, 18 (LCD_SOFTKEY_COL1..5).
// Row-0 headers use the same columns as row-1 values.
//
// MST chain 12→16: GET on every hub entry; RAM edits only; EEPROM + SND on exit when dirty.
//   12 Spd Src Amt Wav; 13 Amp Src Amt Bnd; 14 Ch Omni CC PC; 15 Pd1–Lv3 CC; 16 Tune VInv Uni Trn.
///////////////////////////////////////////////////////////////////////////

/* Refresh CFG mode LCD (and LED preset) for current SoftPanel.Page. */
void UI_Display_Cfg()
{
  switch (SoftPanel.Page)
  {
    case SOFT_PAGE1:
      /* Columns K1..K5 match LCD_SOFTKEY_COL1..5 (1, 6, 10, 14, 18). */
      cfg_prepare_cfg_display(0);

      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("CONFIGURE:          "));
      }
      if (!UI_TempMessageActive())
      {
        lcd.setCursor(0, 1);
        lcd.print(F("MST GLB DEV DMP SYS "));
      }
      break;

    case SOFT_PAGE12:
      cfg_leds_patch_edit_cfg_on_only();
      cfg_masters_begin_page_draw();
      if (SoftPanel.IsNewPage)
      {
        lcd.setCursor(LCD_SOFTKEY_COL1, 0);
        lcd.print(F("SPD"));
        lcd.setCursor(LCD_SOFTKEY_COL2, 0);
        lcd.print(F("SRC"));
        lcd.setCursor(LCD_SOFTKEY_COL3, 0);
        lcd.print(F("AMT"));
        lcd.setCursor(LCD_SOFTKEY_COL4, 0);
        lcd.print(F("WAV"));
      }
      if (!cfg_masters_row1_temp_overlay())
      {
        lcd.setCursor(LCD_SOFTKEY_COL1, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_VIB_SPEED]);
        lcd.setCursor(LCD_SOFTKEY_COL2, 1);
        lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(VIB_Speed_By[matrixMastersRam[MATRIX_MASTER_IDX_VIB_SPEED_MOD_SRC]]))));
        lcd.setCursor(LCD_SOFTKEY_COL3, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_VIB_SPEED_MOD_AMT]);
        lcd.setCursor(LCD_SOFTKEY_COL4, 1);
        lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(VIB_Waves_Name[matrixMastersRam[MATRIX_MASTER_IDX_VIB_WAVEFORM]]))));
      }
      break;

    case SOFT_PAGE13:
      cfg_leds_patch_edit_cfg_on_only();
      cfg_masters_begin_page_draw();
      if (SoftPanel.IsNewPage)
      {
        lcd.setCursor(LCD_SOFTKEY_COL1, 0);
        lcd.print(F("AMP"));
        lcd.setCursor(LCD_SOFTKEY_COL2, 0);
        lcd.print(F("SRC"));
        lcd.setCursor(LCD_SOFTKEY_COL3, 0);
        lcd.print(F("AMT"));
        lcd.setCursor(LCD_SOFTKEY_COL4, 0);
        lcd.print(F("BND"));
      }
      if (!cfg_masters_row1_temp_overlay())
      {
        lcd.setCursor(LCD_SOFTKEY_COL1, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_VIB_AMP]);
        lcd.setCursor(LCD_SOFTKEY_COL2, 1);
        lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(VIB_Amp_By[matrixMastersRam[MATRIX_MASTER_IDX_VIB_AMP_MOD_SRC]]))));
        lcd.setCursor(LCD_SOFTKEY_COL3, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_VIB_AMP_MOD_AMT]);
        lcd.setCursor(LCD_SOFTKEY_COL4, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_BEND_RANGE]);
      }
      break;

    case SOFT_PAGE14:
      cfg_leds_patch_edit_cfg_on_only();
      cfg_masters_begin_page_draw();
      if (SoftPanel.IsNewPage)
      {
        lcd.setCursor(LCD_SOFTKEY_COL1, 0);
        lcd.print(F("CH"));
        lcd.setCursor(LCD_SOFTKEY_COL2, 0);
        lcd.print(F("OMN"));
        lcd.setCursor(LCD_SOFTKEY_COL3, 0);
        lcd.print(F("CC"));
        lcd.setCursor(LCD_SOFTKEY_COL4, 0);
        lcd.print(F("PC"));
      }
      if (!cfg_masters_row1_temp_overlay())
      {
        cfg_lcd_blank_row(1);
        lcd.setCursor(LCD_SOFTKEY_COL1, 1);
        LCD_PrintBCD2((unsigned char)(matrixMastersRam[MATRIX_MASTER_IDX_MIDI_CHANNEL] + 1));
        lcd.setCursor(LCD_SOFTKEY_COL2, 1);
        cfg_masters_lcd_onoff(matrixMastersRam[MATRIX_MASTER_IDX_MIDI_OMNI]);
        lcd.setCursor(LCD_SOFTKEY_COL3, 1);
        cfg_masters_lcd_onoff(matrixMastersRam[MATRIX_MASTER_IDX_MIDI_CONTROLLERS]);
        lcd.setCursor(LCD_SOFTKEY_COL4, 1);
        cfg_masters_lcd_onoff(matrixMastersRam[MATRIX_MASTER_IDX_MIDI_PATCH_CHG]);
      }
      break;

    case SOFT_PAGE15:
      cfg_leds_patch_edit_cfg_on_only();
      cfg_masters_begin_page_draw();
      if (SoftPanel.IsNewPage)
      {
        lcd.setCursor(LCD_SOFTKEY_COL1, 0);
        lcd.print(F("PD1"));
        lcd.setCursor(LCD_SOFTKEY_COL2, 0);
        lcd.print(F("PD2"));
        lcd.setCursor(LCD_SOFTKEY_COL3, 0);
        lcd.print(F("LV2"));
        lcd.setCursor(LCD_SOFTKEY_COL4, 0);
        lcd.print(F("LV3"));
      }
      if (!cfg_masters_row1_temp_overlay())
      {
        cfg_lcd_blank_row(1);
        lcd.setCursor(LCD_SOFTKEY_COL1, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_PEDAL1_CC]);
        lcd.setCursor(LCD_SOFTKEY_COL2, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_PEDAL2_CC]);
        lcd.setCursor(LCD_SOFTKEY_COL3, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_LEVER2_CC]);
        lcd.setCursor(LCD_SOFTKEY_COL4, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_LEVER3_CC]);
      }
      break;

    case SOFT_PAGE16:
      cfg_leds_patch_edit_cfg_on_only();
      cfg_masters_begin_page_draw();
      if (SoftPanel.IsNewPage)
      {
        lcd.setCursor(LCD_SOFTKEY_COL1, 0);
        lcd.print(F("TUN"));
        lcd.setCursor(LCD_SOFTKEY_COL2, 0);
        lcd.print(F("VIn"));
        lcd.setCursor(LCD_SOFTKEY_COL3, 0);
        lcd.print(F("UNI"));
        lcd.setCursor(LCD_SOFTKEY_COL4, 0);
        lcd.print(F("TRN"));
      }
      if (!cfg_masters_row1_temp_overlay())
      {
        cfg_lcd_blank_row(1);
        lcd.setCursor(LCD_SOFTKEY_COL1, 1);
        LCD_DisplayMstSigned3(MatrixMasters_Packed6ToSigned(matrixMastersRam[MATRIX_MASTER_IDX_MASTER_TUNE]));
        lcd.setCursor(LCD_SOFTKEY_COL2, 1);
        cfg_masters_lcd_onoff(matrixMastersRam[MATRIX_MASTER_IDX_VOLUME_INVERT]);
        lcd.setCursor(LCD_SOFTKEY_COL3, 1);
        cfg_masters_lcd_onoff(matrixMastersRam[MATRIX_MASTER_IDX_UNISON_ENABLE]);
        lcd.setCursor(LCD_SOFTKEY_COL4, 1);
        LCD_DisplayMstSigned3(MatrixMasters_Packed6ToSigned(matrixMastersRam[MATRIX_MASTER_IDX_MASTER_TRANSPOSE]));
      }
      break;

    case SOFT_PAGE17:
      cfg_leds_patch_edit_cfg_on_only();
      cfg_masters_begin_page_draw();
      if (SoftPanel.IsNewPage)
      {
        lcd.setCursor(LCD_SOFTKEY_COL1, 0);
        lcd.print(F("BLk"));
        lcd.setCursor(LCD_SOFTKEY_COL2, 0);
        lcd.print(F("GMd"));
        lcd.setCursor(LCD_SOFTKEY_COL3, 0);
        lcd.print(F("GUn"));
        lcd.setCursor(LCD_SOFTKEY_COL4, 0);
        lcd.print(F("G#"));
      }
      if (!cfg_masters_row1_temp_overlay())
      {
        cfg_lcd_blank_row(1);
        lcd.setCursor(LCD_SOFTKEY_COL1, 1);
        cfg_masters_lcd_onoff(MatrixMasters_DecodeMsbOnlyFlag(matrixMastersRam[MATRIX_MASTER_IDX_BANK_LOCK]));
        lcd.setCursor(LCD_SOFTKEY_COL2, 1);
        cfg_masters_lcd_onoff(MatrixMasters_DecodeMsbOnlyFlag(matrixMastersRam[MATRIX_MASTER_IDX_GROUP_MODE_ENABLE]));
        lcd.setCursor(LCD_SOFTKEY_COL3, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_GROUP_NUM_UNITS]);
        lcd.setCursor(LCD_SOFTKEY_COL4, 1);
        LCD_PrintBCD2(matrixMastersRam[MATRIX_MASTER_IDX_GROUP_UNIT_NUMBER]);
      }
      break;

    case SOFT_PAGE2:
      /* GLB 1/4 (basics): CH base MIDI channel (arm K1, enc/±), LOC local control (K2 toggle),
         CLK clock source (arm K3, enc/±), AdF pot ADC blend 1..9 (arm K4, enc/±), Enc dir (K5 toggle). */
      cfg_prepare_cfg_display(0);

      if (SoftPanel.IsNewPage)
        LCD_Clear();
      cfg_lcd_blank_row(0);
      lcd.setCursor(LCD_SOFTKEY_COL1, 0);
      lcd.print(F("CH"));
      lcd.setCursor(LCD_SOFTKEY_COL2, 0);
      lcd.print(F("LOC"));
      lcd.setCursor(LCD_SOFTKEY_COL3, 0);
      lcd.print(F("CLK"));
      lcd.setCursor(LCD_SOFTKEY_COL4, 0);
      lcd.print(F("AdF"));
      lcd.setCursor(LCD_SOFTKEY_COL5, 0);
      lcd.print(F("Enc"));
      cfg_lcd_blank_row(1);
      lcd.setCursor(LCD_SOFTKEY_COL1, 1);
      LCD_PrintBCD2(MIDI_CHANNEL);
      lcd.setCursor(LCD_SOFTKEY_COL2, 1);
      LCD_PrintOnOff(localControl != 0);
      lcd.setCursor(LCD_SOFTKEY_COL3, 1);
      cfg_lcd_print_systm_clock_tag();
      lcd.setCursor(LCD_SOFTKEY_COL4, 1);
      LCD_PrintBCD2(filter_ratio);
      lcd.setCursor(LCD_SOFTKEY_COL5, 1);
      lcd.print(encoder_inverted ? F("INV") : F("NOR"));
      break;

    case SOFT_PAGE24:
      /* GLB 3/4 (zone quick): K1 ZOn toggle zActive, K2 ZId select A-D (enc/±), K3 >>> full editor,
         K4 LO / K5 HI = selected zone split range (enc/±). '!' after the zone letter = rCH/range overlap. */
      cfg_prepare_cfg_display(0);
      if (SoftPanel.IsNewPage)
        LCD_Clear();
      cfg_lcd_blank_row(0);
      lcd.setCursor(LCD_SOFTKEY_COL1, 0);
      lcd.print(F("ZOn"));
      lcd.setCursor(LCD_SOFTKEY_COL2, 0);
      lcd.print(F("ZId"));
      lcd.setCursor(LCD_SOFTKEY_COL3, 0);
      lcd.print(F(">>>"));
      lcd.setCursor(LCD_SOFTKEY_COL4, 0);
      lcd.print(F("LO"));
      lcd.setCursor(LCD_SOFTKEY_COL5, 0);
      lcd.print(F("HI"));
      cfg_lcd_blank_row(1);
      lcd.setCursor(LCD_SOFTKEY_COL1, 1);
      LCD_PrintOnOff(zActive != 0);
      lcd.setCursor(LCD_SOFTKEY_COL2, 1);
      lcd.print((char)((unsigned char)'A' + ui_Zone));
      if (zActive && ZONE_FirstOverlappingPeer(ui_Zone) != 255)
      {
        lcd.setCursor(LCD_SOFTKEY_COL2 + 1, 1);
        lcd.print(F("!"));
      }
      lcd.setCursor(LCD_SOFTKEY_COL4, 1);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(pitchNotation[ZONE[ui_Zone][Z_LOW]]))));
      lcd.setCursor(LCD_SOFTKEY_COL5, 1);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(pitchNotation[ZONE[ui_Zone][Z_HIGH]]))));
      break;

    case SOFT_PAGE22:
      cfg_leds_patch_edit_cfg_on_only();
      if (SoftPanel.IsNewPage)
        LCD_Clear();
      /* GLB 4/4 (full zone editor): LO/HI/rC/tC/TRN; value row aligns under header. */
      cfg_lcd_blank_row(0);
      lcd.setCursor(LCD_SOFTKEY_COL1, 0);
      lcd.print(F("LO"));
      lcd.setCursor(LCD_SOFTKEY_COL2, 0);
      lcd.print(F("HI"));
      lcd.setCursor(LCD_SOFTKEY_COL3, 0);
      lcd.print(F("rC"));
      lcd.setCursor(LCD_SOFTKEY_COL4, 0);
      lcd.print(F("tC"));
      lcd.setCursor(LCD_SOFTKEY_COL5 - 1, 0);
      lcd.print(F("TRN"));
      cfg_lcd_blank_row(1);
      lcd.setCursor(LCD_SOFTKEY_COL1, 1);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(pitchNotation[ZONE[ui_Zone][1]]))));
      lcd.setCursor(LCD_SOFTKEY_COL2, 1);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(pitchNotation[ZONE[ui_Zone][3]]))));
      lcd.setCursor(LCD_SOFTKEY_COL3, 1);
      LCD_PrintBCD2(ZONE[ui_Zone][0]);
      lcd.setCursor(LCD_SOFTKEY_COL4, 1);
      LCD_PrintBCD2(ZONE[ui_Zone][4]);
      lcd.setCursor(LCD_SOFTKEY_COL5 - 1, 1);
      LCD_PrintSigned2((int)ZONE[ui_Zone][2] - (int)Z_TRANSPOSE_MIDDLE);
      if (zActive && ZONE_FirstOverlappingPeer(ui_Zone) != 255)
      {
        lcd.setCursor(LCD_COLUMNS - 2, 1);
        lcd.print(F("!"));
      }
      break;

    case SOFT_PAGE3:
      /* GLB 2/4 (Core-OUT mirror/routing toggles): XCC = CC->SysEx thru (mThru_XCc); ECC = mirror
         inbound CC to Core OUT; P2D = mirror patch/bank nav to Core OUT; N2D = send arp+seq engine
         notes to Core OUT (global CORE_MIRROR_ARPSEQ_NOTES, was per-patch ASd). All On/Off; K5 free. */
      cfg_leds_patch_edit_cfg_on_only();

      if (SoftPanel.IsNewPage)
        LCD_Clear();
      cfg_lcd_blank_row(0);
      lcd.setCursor(LCD_SOFTKEY_COL1, 0);
      lcd.print(F("XCC"));
      lcd.setCursor(LCD_SOFTKEY_COL2, 0);
      lcd.print(F("ECC"));
      lcd.setCursor(LCD_SOFTKEY_COL3, 0);
      lcd.print(F("P2D"));
      lcd.setCursor(LCD_SOFTKEY_COL4, 0);
      lcd.print(F("N2D"));
      cfg_lcd_blank_row(1);
      lcd.setCursor(LCD_SOFTKEY_COL1, 1);
      LCD_PrintOnOff(mThru_XCc != 0);
      lcd.setCursor(LCD_SOFTKEY_COL2, 1);
      LCD_PrintOnOff((coreMirrorFlags & CORE_MIRROR_INCOMING_CC) != 0);
      lcd.setCursor(LCD_SOFTKEY_COL3, 1);
      LCD_PrintOnOff((coreMirrorFlags & CORE_MIRROR_PATCH_NAV) != 0);
      lcd.setCursor(LCD_SOFTKEY_COL4, 1);
      LCD_PrintOnOff((coreMirrorFlags & CORE_MIRROR_ARPSEQ_NOTES) != 0);
      break;

    case SOFT_PAGE4:
      /* Per-device model (6 vs 1000) on KEY1..4; KEY5 + encoder cycles voice group (not yet in EEPROM — define.h). */
      cfg_prepare_cfg_display(1);
      if (SoftPanel.IsNewPage)
        LCD_Clear();
      lcd.setCursor(0, 0);
      lcd.print(F("A"));
      lcd.setCursor(4, 0);
      lcd.print(F("B"));
      lcd.setCursor(8, 0);
      lcd.print(F("C"));
      lcd.setCursor(12, 0);
      lcd.print(F("D"));
      lcd.setCursor(15, 0);
      lcd.print(F("Group"));

      lcd.setCursor(0, 1);
      lcd.print(matrix_model_A ? F("6 ") : F("1K"));
      lcd.setCursor(4, 1);
      lcd.print(matrix_model_B ? F("6 ") : F("1K"));
      lcd.setCursor(8, 1);
      lcd.print(matrix_model_C ? F("6 ") : F("1K"));
      lcd.setCursor(12, 1);
      lcd.print(matrix_model_D ? F("6 ") : F("1K"));
      lcd.setCursor(15, 1);
      lcd.print(F("     "));
      lcd.setCursor(15, 1);
      switch (ui_groupMode) {
        case GROUPNONE:
          lcd.print(F("Off"));
          break;
        case GROUPSOLO:
          lcd.print(F("Solo"));
          break;
        case GROUPDUO:
          lcd.print(F("Duo"));
          break;
        case GROUPTRIO:
          lcd.print(F("Trio"));
          break;
        case GROUPQUARTET:
          lcd.print(F("Quar"));
          break;
        case GROUPDOUBLEDUO:
          lcd.print(F("2Duo"));
          break;
        default:
          lcd.print(F("?"));
          break;
      }
      break;

    case SOFT_PAGE5: /* DUMP: per-bank / system / masters / all banks */
      cfg_prepare_cfg_display(1);
      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
      }
      lcd.setCursor(0, 0);
      lcd.print(F("DUMP CTRLR MEMORY : "));
      lcd.setCursor(0, 1);
      lcd.print(F("Bank"));
      LCD_PrintBCD2(uBank[device]);
      lcd.setCursor(9, 1);
      lcd.print(F("Sys Mst All"));
      break;

    case SOFT_PAGE51:
      cfg_prepare_cfg_display(0);
      if (SoftPanel.IsNewPage)
        LCD_Clear();
      lcd.setCursor(0, 0);
      lcd.print(F("EEPROM OPERATIONS   "));
      if (!UI_TempMessageActive())
      {
        lcd.setCursor(0, 1);
        lcd.print(F("Ext Int Bnk Fac Glob"));
      }
      break;
  }
}

/* Soft-panel button/encoder handling for CONFIGURE (CFG mode) pages. */
void UI_Handle_Cfg()
{
  switch (SoftPanel.Button)
  {
    case SOFT_EDIT_F1:
      if (Shift)
        UI_Arp_ShiftF1Hold();
      else
        UI_Arp_ToggleArpRouting();
      SoftPanel_AckSoftKeyActivity();
      app_flags.Display_DIN_Req = 1;
      return;

    case SOFT_EDIT_F2:
      if (Shift)
        UI_Arp_ShiftF2Latch();
      else
        UI_Arp_ToggleSeqPlay();
      SoftPanel_AckSoftKeyActivity();
      app_flags.Display_DIN_Req = 1;
      return;

    default:
      break;
  }

  if (SoftPanel.Page == SOFT_PAGE1)
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        /* Hub: PAGE does not open SYS/FORMAT (use KEY5 SYS, then KEY1 for EEPROM ops). */
        break;

      case SOFT_EDIT_1:
        if (MatrixMasters_TryEnterFromCfgHub())
        {
          SoftPanel.Page = SOFT_PAGE12;
          SoftPanel_AckSoftKeyActivity();
        }
        break;

      case SOFT_EDIT_2:
        SoftPanel.Page = SOFT_PAGE2;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        SoftPanel.Page = SOFT_PAGE4;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        SoftPanel.Page = SOFT_PAGE5;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5:
        /* SYS: EEPROM format ops (Shift+KEYn); no intermediate SYSTEM page. */
        SoftPanel.Page = SOFT_PAGE51;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_INC:
        break;

      case SOFT_EDIT_DEC:
        break;

      default:
        break;
    }
    if (!(SoftPanel.Button == DIN_PAGE && Shift))
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE12)
  {
    switch (SoftPanel.Button) {

      case DIN_PAGE:
        if (Shift)
          cfg_masters_exit_to_hub();
        else
          SoftPanel.Page = SOFT_PAGE13;
        break;

      case SOFT_EDIT_1:
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        DOUT_PinSet_Keypanel(0, 1, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        DOUT_PinSet_Keypanel(0, 0, 1, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0 && !matrixMastersCapturePending) {
      if (SoftPanel.EditButton == Edit1) {
        SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_VIB_SPEED], 63);
      }
      else if (SoftPanel.EditButton == Edit2) {
        SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_VIB_SPEED_MOD_SRC], 2);
      }
      else if (SoftPanel.EditButton == Edit3) {
        SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_VIB_SPEED_MOD_AMT], 63);
      }
      else if (SoftPanel.EditButton == Edit4) {
        SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_VIB_WAVEFORM], 5);
      }
      else return;
      cfg_masters_commit_after_edit();
    }

    if (!(SoftPanel.Button == DIN_PAGE && Shift) && !cfg_masters_row1_temp_overlay())
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE13)
  {
    switch (SoftPanel.Button) {

      case DIN_PAGE:
        if (Shift)
          SoftPanel.Page = SOFT_PAGE12;
        else
          SoftPanel.Page = SOFT_PAGE14;
        break;

      case SOFT_EDIT_1:
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        DOUT_PinSet_Keypanel(0, 1, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        DOUT_PinSet_Keypanel(0, 0, 1, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0 && !matrixMastersCapturePending) {
      char changed = 0;
      if (SoftPanel.EditButton == Edit1) {
        changed = SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_VIB_AMP], 63);
      }
      else if (SoftPanel.EditButton == Edit2) {
        changed = SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_VIB_AMP_MOD_SRC], 2);
      }
      else if (SoftPanel.EditButton == Edit3) {
        changed = SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_VIB_AMP_MOD_AMT], 63);
      }
      else if (SoftPanel.EditButton == Edit4) {
        changed = cfg_masters_apply_bend_edit();
      }
      else
        return;
      if (changed)
        cfg_masters_commit_after_edit();
    }
    if (!(SoftPanel.Button == DIN_PAGE && !Shift) && !cfg_masters_row1_temp_overlay())
      app_flags.Display_DIN_Req = 1;

  }
  else if (SoftPanel.Page == SOFT_PAGE14)
  {
    switch (SoftPanel.Button) {
      case DIN_PAGE:
        if (Shift)
          SoftPanel.Page = SOFT_PAGE13;
        else
          SoftPanel.Page = SOFT_PAGE15;
        break;

      case SOFT_EDIT_1:
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        cfg_masters_toggle_flag(MATRIX_MASTER_IDX_MIDI_OMNI);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        cfg_masters_toggle_flag(MATRIX_MASTER_IDX_MIDI_CONTROLLERS);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        cfg_masters_toggle_flag(MATRIX_MASTER_IDX_MIDI_PATCH_CHG);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0 && !matrixMastersCapturePending && SoftPanel.EditButton == Edit1) {
      SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_MIDI_CHANNEL], 15);
      cfg_masters_commit_after_edit();
    }
    if (!cfg_masters_row1_temp_overlay())
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE15)
  {
    switch (SoftPanel.Button) {
      case DIN_PAGE:
        if (Shift)
          SoftPanel.Page = SOFT_PAGE14;
        else
          SoftPanel.Page = SOFT_PAGE16;
        break;

      case SOFT_EDIT_1:
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        DOUT_PinSet_Keypanel(0, 1, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        DOUT_PinSet_Keypanel(0, 0, 1, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0 && !matrixMastersCapturePending) {
      if (SoftPanel.EditButton == Edit1) {
        SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_PEDAL1_CC], 120);
      } else if (SoftPanel.EditButton == Edit2) {
        SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_PEDAL2_CC], 120);
      } else if (SoftPanel.EditButton == Edit3) {
        SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_LEVER2_CC], 120);
      } else if (SoftPanel.EditButton == Edit4) {
        SetEncoderValue(&matrixMastersRam[MATRIX_MASTER_IDX_LEVER3_CC], 120);
      } else
        return;
      cfg_masters_commit_after_edit();
    }
    if (!cfg_masters_row1_temp_overlay())
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE16)
  {
    switch (SoftPanel.Button) {

      case DIN_PAGE:
        if (Shift)
          SoftPanel.Page = SOFT_PAGE15;
        else
          SoftPanel.Page = SOFT_PAGE17;
        break;

      case SOFT_EDIT_1:
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        cfg_masters_toggle_flag(MATRIX_MASTER_IDX_VOLUME_INVERT);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        cfg_masters_toggle_flag(MATRIX_MASTER_IDX_UNISON_ENABLE);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0 && !matrixMastersCapturePending) {
      char changed = 0;
      if (SoftPanel.EditButton == Edit1) {
        changed = cfg_masters_apply_signed6_edit(&matrixMastersRam[MATRIX_MASTER_IDX_MASTER_TUNE],
                                                 MATRIX_MASTERS_TUNE_MAX_ABS);
      }
      else if (SoftPanel.EditButton == Edit4) {
        changed = cfg_masters_apply_signed6_edit(&matrixMastersRam[MATRIX_MASTER_IDX_MASTER_TRANSPOSE],
                                                 MATRIX_MASTERS_TRANSPOSE_MAX_ABS);
      }
      else
        return;
      if (changed)
        cfg_masters_commit_after_edit();
    }
    if (!cfg_masters_row1_temp_overlay())
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE17)
  {
    switch (SoftPanel.Button) {

      case DIN_PAGE:
        if (Shift)
          SoftPanel.Page = SOFT_PAGE16;
        break;

      case SOFT_EDIT_1:
        if (!matrixMastersCapturePending)
        {
          matrixMastersRam[MATRIX_MASTER_IDX_BANK_LOCK] = 
              MatrixMasters_EncodeMsbOnlyFlag(!MatrixMasters_DecodeMsbOnlyFlag(matrixMastersRam[MATRIX_MASTER_IDX_BANK_LOCK]));
          cfg_masters_commit_after_edit();
        }
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        if (!matrixMastersCapturePending)
        {
          matrixMastersRam[MATRIX_MASTER_IDX_GROUP_MODE_ENABLE] = 
              MatrixMasters_EncodeMsbOnlyFlag(!MatrixMasters_DecodeMsbOnlyFlag(matrixMastersRam[MATRIX_MASTER_IDX_GROUP_MODE_ENABLE]));
          cfg_masters_commit_after_edit();
        }
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        DOUT_PinSet_Keypanel(0, 0, 1, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0 && !matrixMastersCapturePending) {
      char changed = 0;
      if (SoftPanel.EditButton == Edit3) {
        unsigned char *groupUnits = &matrixMastersRam[MATRIX_MASTER_IDX_GROUP_NUM_UNITS];
        unsigned char oldValue = *groupUnits;
        if (*groupUnits < 1 || *groupUnits > MATRIX_MASTERS_GROUP_UNITS_MAX)
          *groupUnits = MATRIX_MASTERS_GROUP_UNITS_OFF;
        
        int newValue = (int)(*groupUnits) + (int)SoftPanel.EncoderValue;
        if (newValue < MATRIX_MASTERS_GROUP_UNITS_OFF)
          newValue = MATRIX_MASTERS_GROUP_UNITS_OFF;
        if (newValue > MATRIX_MASTERS_GROUP_UNITS_MAX)
          newValue = MATRIX_MASTERS_GROUP_UNITS_MAX;
        
        *groupUnits = (unsigned char)newValue;
        changed = (*groupUnits != oldValue);
      }
      else if (SoftPanel.EditButton == Edit4) {
        unsigned char *groupUnit = &matrixMastersRam[MATRIX_MASTER_IDX_GROUP_UNIT_NUMBER];
        unsigned char oldValue = *groupUnit;
        if (*groupUnit > MATRIX_MASTERS_GROUP_UNIT_MAX)
          *groupUnit = 0;
        
        int newValue = (int)(*groupUnit) + (int)SoftPanel.EncoderValue;
        if (newValue < 0)
          newValue = 0;
        if (newValue > MATRIX_MASTERS_GROUP_UNIT_MAX)
          newValue = MATRIX_MASTERS_GROUP_UNIT_MAX;
        
        *groupUnit = (unsigned char)newValue;
        changed = (*groupUnit != oldValue);
      }
      else
        return;
      if (changed)
        cfg_masters_commit_after_edit();
    }
    if (!cfg_masters_row1_temp_overlay())
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE2) { /* GLB 1/4 basics: CH/LOC/CLK/AdF/Enc — see UI_Display_Cfg glossary */

    switch (SoftPanel.Button) {
      case DIN_PAGE:
        if (Shift) /* first GLB page: no back */
          break;
        EEPROM.update(EEPROM_MIDI_CHANNEL, MIDI_CHANNEL);
        cfg_persist_systm_clock();
        SoftPanel.Page = SOFT_PAGE3; /* -> mirror/routing toggles */
        break;

      case SOFT_EDIT_1: /* CH: arm → encoder / INC/DEC step MIDI_CHANNEL 1..16 */
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: /* LOC: toggle localControl + EEPROM */
        localControl ^= 1;
        EEPROM.update(EEPROM_LOCAL_CONTROL, localControl);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: /* CLK: arm → encoder / INC/DEC step systmClock */
        DOUT_PinSet_Keypanel(0, 0, 1, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: /* AdF: arm → encoder / INC/DEC step pot ADC blend (filter_ratio) */
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5: /* Enc: toggle encoder direction NOR/INV + EEPROM */
        encoder_inverted = !encoder_inverted;
        EEPROM.update(EEPROM_ENCODER_INVERTED, encoder_inverted);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;

    }

    if (SoftPanel.EncoderValue != 0) {
      if (SoftPanel.EditButton == Edit1) {
        SetEncoderValue(&MIDI_CHANNEL, 16);
        if (MIDI_CHANNEL < 1)
          MIDI_CHANNEL = 1;
      }
      else if (SoftPanel.EditButton == Edit3) {
        if (SoftPanel.EncoderValue > 0)
          cfg_systm_clock_advance();
        else
          cfg_systm_clock_retreat();
      }
      else if (SoftPanel.EditButton == Edit4)
        cfg_filter_ratio_wrap_and_store((int)filter_ratio + (int)SoftPanel.EncoderValue);
    }
    if (!(SoftPanel.Button == DIN_PAGE && Shift))
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE24) /* GLB 3/4 zone quick: ZOn/ZId/>>>/LO/HI; encoder/INC/DEC step armed field */
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        ZONE_SaveIfValid(); /* best-effort persist LO/HI edits; navigation is not trapped here */
        SoftPanel.Page = Shift ? SOFT_PAGE3 : SOFT_PAGE22; /* back -> mirrors, forward -> full editor */
        break;

      case SOFT_EDIT_1: /* ZOn: zone split / routing enable zActive (blocked while config overlaps) */
        if (!zActive && ZONE_ConfigHasOverlap())
        {
          cfg_zone_show_overlap_rejected();
          break;
        }
        zActive = !zActive;
        EEPROM.update(EEPROM_Z_ACTIVE, zActive);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: /* ZId: arm → encoder / INC/DEC step ui_Zone A..D */
        DOUT_PinSet_Keypanel(0, 1, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: /* >>>: jump to the full zone editor (LO HI rC tC TRN) */
        ZONE_SaveIfValid();
        SoftPanel.Page = SOFT_PAGE22;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: /* LO: arm → encoder / INC/DEC edit selected zone's low split note */
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5: /* HI: arm → encoder / INC/DEC edit selected zone's high split note */
        DOUT_PinSet_Keypanel(0, 0, 0, 0, 1, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }

    if (SoftPanel.EncoderValue != 0)
    {
      if (SoftPanel.EditButton == Edit2)
        cfg_ui_zone_step(SoftPanel.EncoderValue);
      else if (SoftPanel.EditButton == Edit4)
        cfg_zone_commit_field(ui_Zone, Z_LOW, 127);
      else if (SoftPanel.EditButton == Edit5)
        cfg_zone_commit_field(ui_Zone, Z_HIGH, 127);
    }

    app_flags.Display_DIN_Req = 1;
  }

  else if (SoftPanel.Page == SOFT_PAGE22) /* GLB 4/4 zone editor: Lo/Hi/rC/tC/TRN; zone id on the quick page */
  {
    switch (SoftPanel.Button) {
      case DIN_PAGE:
        if (!ZONE_SaveIfValid())
        {
          cfg_zone_show_overlap_rejected();
          break;
        }
        if (Shift)
          SoftPanel.Page = SOFT_PAGE24; /* back to zone quick page */
        /* forward: zone editor is the last GLB page (terminal, no wrap) */
        break;

      case SOFT_EDIT_1: /* Lo: arm → encoder edits Z_LOW */
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: /* Hi → Z_HIGH */
        DOUT_PinSet_Keypanel(0, 1, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: /* rC → Z_RCH */
        DOUT_PinSet_Keypanel(0, 0, 1, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: /* tC → Z_TCH */
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5: /* Tr → Z_TRANSPOSE */
        DOUT_PinSet_Keypanel(0, 0, 0, 0, 1, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      default: break;
    }
    cfg_zone_apply_encoder_edit(ui_Zone);

    if (!(SoftPanel.Button == DIN_PAGE && !Shift))
      app_flags.Display_DIN_Req = 1;
  }
  /* SOFT_PAGE23: unused in CFG navigation; keys only arm LEDs. */
  else if (SoftPanel.Page == SOFT_PAGE23)
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        if (Shift)
          break;
        SoftPanel.Page = SOFT_PAGE22;
        break;

      case SOFT_EDIT_1: /* SOFT_PAGE23: LED arm only; chain does not use this page */
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        DOUT_PinSet_Keypanel(0, 1, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        DOUT_PinSet_Keypanel(0, 0, 1, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5:
        DOUT_PinSet_Keypanel(0, 0, 0, 0, 1, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_INC:
        break;

      case SOFT_EDIT_DEC:
        break;

      default:
        break;

    }
    app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE3) { /* GLB 2/4 mirror/routing: XCC/ECC/P2D/N2D toggles (all EEPROM-live) */
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        if (Shift)
          SoftPanel.Page = SOFT_PAGE2;   /* back to basics */
        else
          SoftPanel.Page = SOFT_PAGE24;  /* forward to zone quick page */
        break;

      case SOFT_EDIT_1: /* XCC: CC→SysEx translator path (mThru_XCc) + EEPROM */
        mThru_XCc = !mThru_XCc;
        EEPROM.update(EEPROM_MTHRU_XCC, mThru_XCc);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: /* ECC: mirror inbound CC to Core OUT */
        cfg_core_mirror_toggle(CORE_MIRROR_INCOMING_CC);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: /* P2D: mirror bank/program nav to Core OUT */
        cfg_core_mirror_toggle(CORE_MIRROR_PATCH_NAV);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: /* N2D: send arp+seq engine notes to Core OUT (global; syncs arp_send_notes) */
        cfg_core_mirror_toggle(CORE_MIRROR_ARPSEQ_NOTES);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }

    app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE4)
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        break;

      case SOFT_EDIT_1:
        matrix_model_A = !matrix_model_A;
        EEPROM.update(EEPROM_MATRIX_MODEL_A, matrix_model_A);
        if (matrix_model_A == MATRIX_6)
          MatrixMasters_Invalidate();
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        matrix_model_B = !matrix_model_B;
        EEPROM.update(EEPROM_MATRIX_MODEL_B, matrix_model_B);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        matrix_model_C = !matrix_model_C;
        EEPROM.update(EEPROM_MATRIX_MODEL_C, matrix_model_C);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        matrix_model_D = !matrix_model_D;
        EEPROM.update(EEPROM_MATRIX_MODEL_D, matrix_model_D);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5:
        DOUT_PinSet_Keypanel(0, 0, 0, 0, 1, 0);
        ++ui_groupMode;
        if (ui_groupMode > 5)
          ui_groupMode = 0;
        groupMode = ui_groupMode;
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0 && SoftPanel.EditButton == Edit5)
    {
      int wrappedGroup = (int)ui_groupMode + (int)SoftPanel.EncoderValue;
      while (wrappedGroup < 0)
        wrappedGroup += 6;
      while (wrappedGroup > 5)
        wrappedGroup -= 6;
      ui_groupMode = (unsigned char)wrappedGroup;
      groupMode = ui_groupMode;
    }

    app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE51)
  {
    /* Factory FORMAT: ext EEPROM, int EEPROM, patch table, system + masters */
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        if (Shift)
          SoftPanel.Page = SOFT_PAGE1;
        break;

      case SOFT_EDIT_1:
        if (!cfg_require_shift_for_format(F(" Shift+KEY1=format  ")))
          break;
        FORMAT_Memory(1);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        if (!cfg_require_shift_for_format(F(" Shift+KEY2=format  ")))
          break;
        FORMAT_Memory(2);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        if (!cfg_require_shift_for_format(F(" Shift+KEY3=format  ")))
          break;
        FORMAT_Memory(3);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        if (!cfg_require_shift_for_format(F(" Shift+KEY4=format  ")))
          break;
        FORMAT_Memory(5);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5:
        if (!cfg_require_shift_for_format(F(" Shift+KEY5=format  ")))
          break;
        FORMAT_Memory(4);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    app_flags.Display_DIN_Req = 1;
  }
  else
  {
    switch (SoftPanel.Button)
    { /* DUMP (SOFT_PAGE5): sysex export helpers */
      case DIN_PAGE:
        break;

      case SOFT_EDIT_1: /* Dump current bank to Core + Matrix device UART */
        DumpCtrlrBank(INTERFACE_SERIAL3, uBank[device]);
        DumpCtrlrBank(INTERFACE_SERIAL, uBank[device]);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: /* Bank select uses encoder (Edit2); no soft-key action */
        break;

      case SOFT_EDIT_3:
        SendCtrlrSystemCfg(INTERFACE_SERIAL3);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        cfg_dump_mst_handle_key4();
        break;

      case SOFT_EDIT_5:
        /* All banks on Core UART (device loop), then system config */
        for (unsigned char i = 0; i <= uBANK_MAX; ++i)
        {
          MIDI_SetBank(INTERFACE_SERIAL3, i);
          DumpCtrlrBank(INTERFACE_SERIAL3, i);
        }
        SendCtrlrSystemCfg(INTERFACE_SERIAL3);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0) {
      if (SoftPanel.EditButton == Edit2) {
        SetEncoderValue(&uBank[device], uBANK_MAX);
      }
    }
    app_flags.Display_DIN_Req = 1;
  }
}
