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
#include "ui_cfg.h"
#include "ui_filter.h"
#include "oner.h"
#include <uClock.h>

/* PROGMEM labels for vibrato LFO wave (VIB page, row 1). */
const char VIB_Waves_Name0[] PROGMEM = {"TRI"};
const char VIB_Waves_Name1[] PROGMEM = {"USW"};
const char VIB_Waves_Name2[] PROGMEM = {"DSW"};
const char VIB_Waves_Name3[] PROGMEM = {"SQR"};
const char VIB_Waves_Name4[] PROGMEM = {"RAN"};
const char VIB_Waves_Name5[] PROGMEM = {"NOI"};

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

static void cfg_systm_clock_advance(void)
{
  ++systmClock;
  if (systmClock > MTRGCLK)
    systmClock = INTCLK;
}

static void cfg_systm_clock_retreat(void)
{
  if (systmClock == INTCLK)
    systmClock = MTRGCLK;
  else
    --systmClock;
}

static void cfg_persist_systm_clock(void)
{
  EEPROM.update(EEPROM_SYS_CLK, systmClock);
}

static void cfg_core_mirror_toggle(unsigned char single_bit_mask)
{
  coreMirrorFlags ^= single_bit_mask;
  coreMirrorFlags &= (CORE_MIRROR_INCOMING_CC | CORE_MIRROR_PATCH_NAV);
  EEPROM.update(EEPROM_CORE_MIRROR, coreMirrorFlags);
}

/* FORMAT page: destructive erase only with Shift held. */
static unsigned char cfg_require_shift_for_format(const __FlashStringHelper *shiftHint)
{
  if (Shift)
    return 1;
  lcd.setCursor(0, 1);
  lcd.print(shiftHint);
  elapsedTime = 0;
  return 0;
}

void UI_Cfg_FlushOnExitCfg(unsigned char page)
{
  switch (page)
  {
    case SOFT_PAGE2:
      EEPROM.update(EEPROM_MIDI_CHANNEL, MIDI_CHANNEL);
      break;
    case SOFT_PAGE24:
      EEPROM.update(EEPROM_SYS_CLK, systmClock);
      break;
    case SOFT_PAGE21:
      STORE_GlobalParameters();
      break;
    case SOFT_PAGE22:
      ZONE_Save();
      break;
    case SOFT_PAGE11:
    case SOFT_PAGE12:
      STORE_GlobalParameters();
      break;
    default:
      break;
  }
}

/////////////////////////////////////////////////////////////////////////////
// CFG LCD layout (20×2): five soft keys; columns 1, 6, 10, 14, 18 (LCD_SOFTKEY_COL1..5).
// Row-0 headers use the same columns as row-1 values.
//
// MID sub-chain: SOFT_PAGE2 → 24 → 21 → 22 (persist via UI_Cfg_FlushOnExitCfg where applicable).
//   SOFT_PAGE2: CH = base MIDI channel 1..16 (MIDI_CHANNEL, EEPROM_MIDI_CHANNEL). KEY1 arms encoder / INC / DEC.
//     LOC = localControl: Matrix-facing UI from Ctrlr keys/pots (EEPROM_LOCAL_CONTROL).
//     ECC = mirror incoming CC to Core OUT (CORE_MIRROR_INCOMING_CC, EEPROM_CORE_MIRROR).
//     P2D = bank/program UI mirror to Core OUT (CORE_MIRROR_PATCH_NAV, same EEPROM byte).
//     XCC = mThru_XCc: inbound CC → voice SysEx translator + RAM (EEPROM_MTHRU_XCC). Row1 * = on.
//   SOFT_PAGE24: CLK = systmClock source (EEPROM_SYS_CLK): INT, Mid (MIDI F8), s24, Trg, mTg; Sys if EEPROM == SYSCLK (define.h; not advanced by KEY1 wrap).
//     ZOn = zActive: keyboard zone split/routing (EEPROM_Z_ACTIVE). Row1 Y/N.
//   SOFT_PAGE21: P1/P2 pedal CC# (GlobalParameters[17],[18]); L1/L2 lever CC# ([19],[20]); MCT = GP[13] Matrix MIDI controllers on/off.
//   SOFT_PAGE22: Zone A–D (ui_Zone, column 19). Lo/Hi keys (ZONE[][Z_LOW], Z_HIGH); rC/tC receive/transmit MIDI channel; Tr = Z_TRANSPOSE (LCD shows ±5 around middle; oner.h).
//   SOFT_PAGE3 (MISC): AdF = ADC blend filter_ratio 1..9 (EEPROM_FILTER_RATIO); Enc = encoder invert NOR/INV (EEPROM_ENCODER_INVERTED).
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
        lcd.setCursor(0, 1);
        lcd.print(F("VIB MID MISC DEV DMP"));
      }
      break;

    case SOFT_PAGE50:
      /* CFG PAGE from CONFIGURE home: KEY1 opens FORMAT UI (SOFT_PAGE51); erase there. */
      cfg_prepare_cfg_display(0);
      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("SYSTEM              "));
        lcd.setCursor(0, 1);
        lcd.print(F("KEY1: Format menu   "));
      }
      break;

    case SOFT_PAGE11:
      /* Row1: speed, speed mod src, amount, wave, GLOBAL (Gbl); KEY arms column encoder route. */
      cfg_leds_patch_edit_cfg_on_only();
      /* Keypanel not cleared here so VIB armed-column LEDs from the handler stay visible. */

      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("SPD MOD AMNT WAV GBL"));
      }
      lcd.setCursor(1, 1);
      LCD_PrintBCD2(GlobalParameters[1]);
      lcd.setCursor(4, 1);
      //LCD_PrintBCD2(GlobalParameters[2]);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(VIB_Speed_By[GlobalParameters[2]]))));
      lcd.setCursor(9, 1);
      LCD_PrintBCD2(GlobalParameters[3]);
      lcd.setCursor(13, 1);
      //LCD_PrintBCD2(GlobalParameters[4]);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(VIB_Waves_Name[GlobalParameters[4]]))));
      lcd.setCursor(17, 1);
      lcd.print(F("Get"));
      break;

    case SOFT_PAGE12:
      /* Second VIB row: amplitude path; BND column = GlobalParameters[164] (range clamp 0–24 in handler). */
      cfg_leds_patch_edit_cfg_on_only();
      /* Keypanel not cleared here so VIB armed-column LEDs from the handler stay visible. */

      if (SoftPanel.IsNewPage) {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("AMP MOD AMNT BND GBL"));
      }
      lcd.setCursor(1, 1);
      LCD_PrintBCD2(GlobalParameters[5]);
      lcd.setCursor(4, 1);
      // LCD_PrintBCD2(GlobalParameters[6]);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(VIB_Amp_By[GlobalParameters[6]]))));
      lcd.setCursor(9, 1);
      LCD_PrintBCD2(GlobalParameters[7]);
      lcd.setCursor(14, 1);
      LCD_PrintBCD2(GlobalParameters[164]);
      lcd.setCursor(17, 1);
      lcd.print(F("Snd"));

      break;

    case SOFT_PAGE2:
      /* MID hub 1/4: CH, LOC, XCC / ECC / P2D. Row0/1 same columns. */
      cfg_prepare_cfg_display(0);

      if (SoftPanel.IsNewPage)
        LCD_Clear();
      cfg_lcd_blank_row(0);
      lcd.setCursor(LCD_SOFTKEY_COL1, 0);
      lcd.print(F("CH"));
      lcd.setCursor(LCD_SOFTKEY_COL2, 0);
      lcd.print(F("LOC"));
      lcd.setCursor(LCD_SOFTKEY_COL3, 0);
      lcd.print(F("XCC"));
      lcd.setCursor(LCD_SOFTKEY_COL4, 0);
      lcd.print(F("ECC"));
      lcd.setCursor(LCD_SOFTKEY_COL5, 0);
      lcd.print(F("P2D"));
      cfg_lcd_blank_row(1);
      lcd.setCursor(LCD_SOFTKEY_COL1, 1);
      LCD_PrintBCD2(MIDI_CHANNEL);
      lcd.setCursor(LCD_SOFTKEY_COL2, 1);
      lcd.print(localControl ? F("Y") : F("N"));
      lcd.setCursor(LCD_SOFTKEY_COL3, 1);
      lcd.print(mThru_XCc ? F("*") : F("."));
      lcd.setCursor(LCD_SOFTKEY_COL4, 1);
      lcd.print((coreMirrorFlags & CORE_MIRROR_INCOMING_CC) ? F("*") : F("."));
      lcd.setCursor(LCD_SOFTKEY_COL5, 1);
      lcd.print((coreMirrorFlags & CORE_MIRROR_PATCH_NAV) ? F("*") : F("."));
      break;

    case SOFT_PAGE24:
      /* MID 2/4: CLK cycles systmClock; ZOn toggles zActive; INC/DEC also step CLK. */
      cfg_prepare_cfg_display(0);
      if (SoftPanel.IsNewPage)
        LCD_Clear();
      /* Row0 CLK/ZOn; row1 clock tag + split Y/N under K2. */
      cfg_lcd_blank_row(0);
      lcd.setCursor(LCD_SOFTKEY_COL1, 0);
      lcd.print(F("CLK"));
      lcd.setCursor(LCD_SOFTKEY_COL2, 0);
      lcd.print(F("ZOn"));
      cfg_lcd_blank_row(1);
      lcd.setCursor(LCD_SOFTKEY_COL1, 1);
      /* Tags: INT uClock; Mid UART F8; s24 jack; Trg gate; mTg; Sys EEPROM legacy; ??? = corrupt/unknown. */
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
      lcd.setCursor(LCD_SOFTKEY_COL2, 1);
      lcd.print(zActive ? F("Y") : F("N"));
      break;

    case SOFT_PAGE21:
      /* MID 3/4: P1/P2/L1/L2 CC#, MCT = controllers on (GP[13]); encoder on armed row; KEY5 toggles MCT. */
      cfg_leds_patch_edit_cfg_on_only();
      if (SoftPanel.IsNewPage)
        LCD_Clear();
      cfg_lcd_blank_row(0);
      lcd.setCursor(LCD_SOFTKEY_COL1, 0);
      lcd.print(F("P1"));
      lcd.setCursor(LCD_SOFTKEY_COL2, 0);
      lcd.print(F("P2"));
      lcd.setCursor(LCD_SOFTKEY_COL3, 0);
      lcd.print(F("L1"));
      lcd.setCursor(LCD_SOFTKEY_COL4, 0);
      lcd.print(F("L2"));
      lcd.setCursor(LCD_SOFTKEY_COL5, 0);
      lcd.print(F("MCT"));
      cfg_lcd_blank_row(1);
      lcd.setCursor(LCD_SOFTKEY_COL1, 1);
      LCD_PrintBCD2(GlobalParameters[17]);
      lcd.setCursor(LCD_SOFTKEY_COL2, 1);
      LCD_PrintBCD2(GlobalParameters[18]);
      lcd.setCursor(LCD_SOFTKEY_COL3, 1);
      LCD_PrintBCD2(GlobalParameters[19]);
      lcd.setCursor(LCD_SOFTKEY_COL4, 1);
      LCD_PrintBCD2(GlobalParameters[20]);
      lcd.setCursor(LCD_SOFTKEY_COL5, 1);
      lcd.print(GlobalParameters[13] ? F("Y") : F("N"));
      break;

    case SOFT_PAGE22:
      cfg_leds_patch_edit_cfg_on_only();
      if (SoftPanel.IsNewPage)
        LCD_Clear();
      /* MID 4/4: Lo/Hi keys, rC in ch, tC out ch, Tr octaves; trailing A-D = ui_Zone (see block comment above). */
      cfg_lcd_blank_row(0);
      lcd.setCursor(LCD_SOFTKEY_COL1, 0);
      lcd.print(F("Lo"));
      lcd.setCursor(LCD_SOFTKEY_COL2, 0);
      lcd.print(F("Hi"));
      lcd.setCursor(LCD_SOFTKEY_COL3, 0);
      lcd.print(F("rC"));
      lcd.setCursor(LCD_SOFTKEY_COL4, 0);
      lcd.print(F("tC"));
      lcd.setCursor(LCD_SOFTKEY_COL5, 0);
      lcd.print(F("Tr"));
      lcd.setCursor(19, 0);
      lcd.print((char)((unsigned char)'A' + ui_Zone));
      cfg_lcd_blank_row(1);
      lcd.setCursor(LCD_SOFTKEY_COL1, 1);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(pitchNotation[ZONE[ui_Zone][1]]))));
      lcd.setCursor(LCD_SOFTKEY_COL2, 1);
      lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(pitchNotation[ZONE[ui_Zone][3]]))));
      lcd.setCursor(LCD_SOFTKEY_COL3, 1);
      LCD_PrintBCD2(ZONE[ui_Zone][0]);
      lcd.setCursor(LCD_SOFTKEY_COL4, 1);
      LCD_PrintBCD2(ZONE[ui_Zone][4]);
      lcd.setCursor(LCD_SOFTKEY_COL5, 1);
      LCD_Display7BitSigned(ZONE[ui_Zone][2] - 5);
      break;

    case SOFT_PAGE3:
      /* MISC: AdF = pot ADC EMA blend 1..9 (filter_ratio); Enc = encoder direction NOR/INV. */
      cfg_leds_patch_edit_cfg_on_only();

      if (SoftPanel.IsNewPage)
        LCD_Clear();
      cfg_lcd_blank_row(0);
      lcd.setCursor(LCD_SOFTKEY_COL1, 0);
      lcd.print(F("AdF"));
      lcd.setCursor(LCD_SOFTKEY_COL2, 0);
      lcd.print(F("Enc"));
      cfg_lcd_blank_row(1);
      lcd.setCursor(LCD_SOFTKEY_COL1, 1);
      LCD_PrintBCD2(filter_ratio);
      lcd.setCursor(LCD_SOFTKEY_COL2, 1);
      lcd.print(encoder_inverted ? F("INV") : F("NOR"));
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
      lcd.print(F("FORMAT EEPROM       "));
      lcd.setCursor(0, 1);
      lcd.print(F("Ext Int Init Sys    "));
      break;
  }
}

/* Soft-panel button/encoder handling for CONFIGURE (CFG mode) pages. */
void UI_Handle_Cfg()
{
  if (SoftPanel.Page == SOFT_PAGE1)
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        if (!Shift)
          SoftPanel.Page = SOFT_PAGE50;
        break;

      case SOFT_EDIT_1:
        SoftPanel.Page = SOFT_PAGE11;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        SoftPanel.Page = SOFT_PAGE2;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        SoftPanel.Page = SOFT_PAGE3;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        SoftPanel.Page = SOFT_PAGE4;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5:
        SoftPanel.Page = SOFT_PAGE5;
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
  else if (SoftPanel.Page == SOFT_PAGE50)
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        if (Shift)
          SoftPanel.Page = SOFT_PAGE1;
        break;

      case SOFT_EDIT_1:
        SoftPanel.Page = SOFT_PAGE51;
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }
    if (!(SoftPanel.Button == DIN_PAGE && !Shift))
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE11)
  {
    switch (SoftPanel.Button) {

      case DIN_PAGE:
        if (Shift)
          break;
        STORE_GlobalParameters();
        SoftPanel.Page = SOFT_PAGE12;
        break;

      case SOFT_EDIT_1: /* Vibrato speed (GlobalParameters[1]) */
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
        MIDI_RequestMastersParameters(INTERFACE_SERIAL);

#if DEBUG_din
        Serial.print(F("MIDI_RequestMastersParameters ")); Serial.println(INTERFACE_SERIAL, DEC);
#endif
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_INC:
        break;

      case SOFT_EDIT_DEC:
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0) {
      if (SoftPanel.EditButton == Edit1) {
        SetEncoderValue(&GlobalParameters[1], 63);
      }
      else if (SoftPanel.EditButton == Edit2) {
        SetEncoderValue(&GlobalParameters[2], 2);
      }
      else if (SoftPanel.EditButton == Edit3) {
        SetEncoderValue(&GlobalParameters[3], 63);
      }
      else if (SoftPanel.EditButton == Edit4) {
        SetEncoderValue(&GlobalParameters[4], 5); /* Wave index: same order as main LFO (tri, d.saw, u.saw, sqr, rnd, noise). */
      }
      else return;
    }

    if (!(SoftPanel.Button == DIN_PAGE && Shift))
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE12)
  {
    switch (SoftPanel.Button) {

      case DIN_PAGE:
        /* Terminal: plain PAGE no-op; Shift+PAGE returns to VIB page 1. */
        if (Shift)
        {
          STORE_GlobalParameters();
          SoftPanel.Page = SOFT_PAGE11;
        }
        break;

      case SOFT_EDIT_1: /* vibration amp (GlobalParameters[5]) */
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
        STORE_GlobalParameters();
        SendGlobalParameters(INTERFACE_SERIAL); /* Matrix device UART */
        SendGlobalParameters(INTERFACE_SERIAL3); /* Core out (e.g. DAW) */
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_INC:
        break;

      case SOFT_EDIT_DEC:
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0) {
      if (SoftPanel.EditButton == Edit1) {
        SetEncoderValue(&GlobalParameters[5], 63);
      }
      else if (SoftPanel.EditButton == Edit2) {
        SetEncoderValue(&GlobalParameters[6], 2);
      }
      else if (SoftPanel.EditButton == Edit3) {
        SetEncoderValue(&GlobalParameters[7], 63);
      }
      else if (SoftPanel.EditButton == Edit4) {
        SetEncoderValue(&GlobalParameters[164], 24);
      }
      else return;
    }
    /* Plain PAGE is a no-op here: avoid redundant LCD refresh. */
    if (!(SoftPanel.Button == DIN_PAGE && !Shift))
      app_flags.Display_DIN_Req = 1;

  }
  else if (SoftPanel.Page == SOFT_PAGE2) { /* MID 1/4: CH/LOC/XCC/ECC/P2D — see UI_Display_Cfg glossary */

    switch (SoftPanel.Button) {
      case DIN_PAGE:
        if (Shift)
          break;
        EEPROM.update(EEPROM_MIDI_CHANNEL, MIDI_CHANNEL);
        SoftPanel.Page = SOFT_PAGE24;
        break;

      case SOFT_EDIT_1: /* CH: arm encoder → MIDI_CHANNEL 1..16 */
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: /* LOC: toggle localControl + EEPROM */
        localControl ^= 1;
        EEPROM.update(EEPROM_LOCAL_CONTROL, localControl);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: /* XCC: CC→SysEx translator path (mThru_XCc) + EEPROM */
        mThru_XCc = !mThru_XCc;
        EEPROM.update(EEPROM_MTHRU_XCC, mThru_XCc);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: /* ECC: mirror incoming CC to Core OUT */
        cfg_core_mirror_toggle(CORE_MIRROR_INCOMING_CC);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5: /* P2D: mirror bank/program UI to Core OUT */
        cfg_core_mirror_toggle(CORE_MIRROR_PATCH_NAV);
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;

    }
#if DEBUG_device
    Serial.print(F("midi channel = ")); Serial.println(MIDI_CHANNEL, DEC);
    Serial.print(F("MATRIX_MODELE_A = ")); Serial.println(matrix_model_A, DEC);
    Serial.print(F("MATRIX_MODELE_B = ")); Serial.println(matrix_model_B, DEC);
    Serial.print(F("MATRIX_MODELE_C = ")); Serial.println(matrix_model_C, DEC);
    Serial.print(F("MATRIX_MODELE_D = ")); Serial.println(matrix_model_D, DEC);
#endif

    if (SoftPanel.EncoderValue != 0) {
      if (SoftPanel.EditButton == Edit1) {
        SetEncoderValue(&MIDI_CHANNEL, 16);
        if (MIDI_CHANNEL < 1)
          MIDI_CHANNEL = 1;
      }
    }
    if (!(SoftPanel.Button == DIN_PAGE && Shift))
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE24) /* MID 2/4: CLK + ZOn (zActive); INC/DEC = CLK */
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        if (Shift)
        {
          cfg_persist_systm_clock();
          SoftPanel.Page = SOFT_PAGE2;
        }
        else
        {
          cfg_persist_systm_clock();
          SoftPanel.Page = SOFT_PAGE21;
        }
        break;

      case SOFT_EDIT_1: /* CLK: advance systmClock */
        cfg_systm_clock_advance();
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: /* ZOn: zone split / routing enable zActive */
        zActive = !zActive;
        EEPROM.update(EEPROM_Z_ACTIVE, zActive);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_INC:
        cfg_systm_clock_advance();
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_DEC:
        cfg_systm_clock_retreat();
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }

    app_flags.Display_DIN_Req = 1;
  }

  else if (SoftPanel.Page == SOFT_PAGE21) /* MID 3/4: P1/P2/L1/L2 CC# + MCT (GP[13]); encoder on armed row */
  {
    switch (SoftPanel.Button) {
      case DIN_PAGE:
        if (Shift)
        {
          STORE_GlobalParameters();
          SoftPanel.Page = SOFT_PAGE24;
        }
        else
        {
          STORE_GlobalParameters();
          SendGlobalParameters(INTERFACE_SERIAL); /* Matrix device UART */
          SendGlobalParameters(INTERFACE_SERIAL3); /* Core out (e.g. DAW) */
          SoftPanel.Page = SOFT_PAGE22;
        }
        break;

      case SOFT_EDIT_1: /* arm P1 → encoder edits GlobalParameters[17] (Pedal 1 CC#) */
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2: /* arm P2 → GlobalParameters[18] Pedal 2 CC# */
        DOUT_PinSet_Keypanel(0, 1, 0, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: /* arm L1 → GlobalParameters[19] Lever 2 CC# */
        DOUT_PinSet_Keypanel(0, 0, 1, 0, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: /* arm L2 → GlobalParameters[20] Lever 3 CC# */
        DOUT_PinSet_Keypanel(0, 0, 0, 1, 0, 0);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5: /* MCT: toggle GlobalParameters[13] (Matrix MIDI controllers on/off) */
        DOUT_PinSet_Keypanel(0, 0, 0, 0, 1, 0);
        ++GlobalParameters[13];
        if (GlobalParameters[13] > 1)
          GlobalParameters[13] = 0;
        STORE_GlobalParameters();
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_INC:
        break;

      case SOFT_EDIT_DEC:
        break;

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0) {
      if (SoftPanel.EditButton == Edit1) {
        SetEncoderValue(&GlobalParameters[17], 120); /* P1 */
      } else if (SoftPanel.EditButton == Edit2) {
        SetEncoderValue(&GlobalParameters[18], 120); /* P2 */
      } else if (SoftPanel.EditButton == Edit3) {
        SetEncoderValue(&GlobalParameters[19], 120); /* L1 Lever2 */
      } else if (SoftPanel.EditButton == Edit4) {
        SetEncoderValue(&GlobalParameters[20], 120); /* L2 Lever3 */
      } else
        return;
    }

    app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE22) /* MID 4/4: zone split Lo/Hi/rC/tC/Tr; ±/+ zone with INC/DEC */
  {
    switch (SoftPanel.Button) {
      case DIN_PAGE:
        ZONE_Save();
        if (Shift)
          SoftPanel.Page = SOFT_PAGE21;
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

      case SOFT_EDIT_INC: /* next zone A→D */
        ++ui_Zone;
        if (ui_Zone > 3) ui_Zone = 3;
        break;

      case SOFT_EDIT_DEC: /* previous zone */
        --ui_Zone;
        if (ui_Zone == 255) ui_Zone = 0;
        break;

      default: break;
    }
    if (SoftPanel.EncoderValue != 0) {
      if (SoftPanel.EditButton == Edit3) { /* rC */
        SetEncoderValue(&ZONE[ui_Zone][Z_RCH], 16);
        if (ZONE[ui_Zone][Z_RCH] == 0)
          ZONE[ui_Zone][Z_RCH] = 1;
      } else if (SoftPanel.EditButton == Edit1) { /* Lo */
        SetEncoderValue(&ZONE[ui_Zone][Z_LOW], 127);
        if (ZONE[ui_Zone][Z_LOW] < 0)
          ZONE[ui_Zone][Z_LOW] = 0;
      } else if (SoftPanel.EditButton == Edit5) { /* Tr */
        SetEncoderValue(&ZONE[ui_Zone][Z_TRANSPOSE], 10);
      } else if (SoftPanel.EditButton == Edit2) { /* Hi */
        SetEncoderValue(&ZONE[ui_Zone][Z_HIGH], 127);
        if (ZONE[ui_Zone][Z_HIGH] < 0)
          ZONE[ui_Zone][Z_HIGH] = 0;
      } else if (SoftPanel.EditButton == Edit4) { /* tC */
        SetEncoderValue(&ZONE[ui_Zone][Z_TCH], 16);
        if (ZONE[ui_Zone][Z_TCH] == 0)
          ZONE[ui_Zone][Z_TCH] = 1;
      } else {
        return;
      }
    }

    if (!(SoftPanel.Button == DIN_PAGE && !Shift))
      app_flags.Display_DIN_Req = 1;
  }
  /* SOFT_PAGE23: unused in normal MID navigation; keys only arm LEDs. */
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
  else if (SoftPanel.Page == SOFT_PAGE3) { /* MISC: AdF blend + encoder direction; K1 arm AdF for encoder */
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        break;

      case SOFT_EDIT_1:
        DOUT_PinSet_Keypanel(1, 0, 0, 0, 0, 0);
        cfg_filter_ratio_wrap_and_store((int)filter_ratio + 1);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        encoder_inverted = !encoder_inverted;
        EEPROM.update(EEPROM_ENCODER_INVERTED, encoder_inverted);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_INC:
      case SOFT_EDIT_DEC:
      {
        signed char delta = (SoftPanel.Button == SOFT_EDIT_INC) ? 1 : -1;
        cfg_filter_ratio_wrap_and_store((int)filter_ratio + delta);
        SoftPanel_AckSoftKeyActivity();
        break;
      }

      default:
        break;
    }
    if (SoftPanel.EncoderValue != 0 && SoftPanel.EditButton == Edit1)
      cfg_filter_ratio_wrap_and_store((int)filter_ratio + (int)SoftPanel.EncoderValue);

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
        EEPROM.update(EEPROM_MATRIX_MODELE_A, matrix_model_A);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        matrix_model_B = !matrix_model_B;
        EEPROM.update(EEPROM_MATRIX_MODELE_B, matrix_model_B);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        matrix_model_C = !matrix_model_C;
        EEPROM.update(EEPROM_MATRIX_MODELE_C, matrix_model_C);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        matrix_model_D = !matrix_model_D;
        EEPROM.update(EEPROM_MATRIX_MODELE_D, matrix_model_D);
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
        SoftPanel.Page = SOFT_PAGE50;
        break;

      case SOFT_EDIT_1:
        if (!cfg_require_shift_for_format(F(" Shift+KEY1=format  ")))
          break;
        FORMAT_Memory(1);
        lcd.setCursor(0, 1);
        lcd.print(F("Ext.EEPROM formatted "));
        elapsedTime = 0;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_2:
        if (!cfg_require_shift_for_format(F(" Shift+KEY2=format  ")))
          break;
        FORMAT_Memory(2);
        lcd.setCursor(0, 1);
        lcd.print(F("Int.EEPROM formatted "));
        elapsedTime = 0;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:
        if (!cfg_require_shift_for_format(F(" Shift+KEY3=format  ")))
          break;
        FORMAT_Memory(3);
        lcd.setCursor(0, 1);
        lcd.print(F(" Patch 000-999 ready "));
        elapsedTime = 0;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        if (!cfg_require_shift_for_format(F(" Shift+KEY4=format  ")))
          break;
        FORMAT_Memory(4);
        lcd.setCursor(0, 1);
        lcd.print(F(" Sys & Masters ready "));
        elapsedTime = 0;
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
        /* GlobalParameters snapshot to Core + Matrix */
        SendGlobalParameters(INTERFACE_SERIAL3);
        SendGlobalParameters(INTERFACE_SERIAL);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5:
        /* All banks on Core UART (device loop), then globals + system config */
        for (unsigned char i = 0; i <= uBANK_MAX; ++i)
        {
          MIDI_SetBank(INTERFACE_SERIAL3, i);
          DumpCtrlrBank(INTERFACE_SERIAL3, i);
        }
        SendGlobalParameters(INTERFACE_SERIAL3);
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
