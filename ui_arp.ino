
#include "chaosmatrix.h"
#include "define.h"
#include "softpanel.h"
#include "ui_arp.h"
#include "din.h"
#include "lcd.h"
#include "arp.h"
#include "memo.h"
#include "seq.h"

#define BPM_Max 230 // less than 255
#define BPM_min 20 // more than 0
#define ui_aGate_Max 1024
#define aMltp_MAX 4

// array to correspond ui_aSpeed and musical beat denominations
const unsigned int arp_div[14] = { // for 24ppqn
  0,  // 64:4 = 16:1 = thirty-second note (16 plays per quarter note)
  2,  // 12:1 = dotted thirty-second note
  3, // 32:4 = 8:1 = sixteenth note
  4, // 6:1 = dotted sixteenth note
  6, // 16:4 = 4:1 = eighth note
  8, // 3:1 = 3 play per 1 black
  12, // 8:4 = 2:1 = quarter note
  16, // 3:2 = dotted eighth note
  24, // 1:1 = quarter note (24 ppqn)
  36, // 2:3 = dotted quarter note
  48, // 1:2 = half note
  72, // 3:4 dotted half note (lasts 3 beats in 4/4)
  96, // 1:4 = whole note (lasts 4 beats in 4/4)
  144,// dotted whole note
};

////////// explain note in a musical way instead of unsigned char :
const char pitchNotation0[] PROGMEM = {"C-1 "};
const char pitchNotation1[] PROGMEM = {"C#-1"};
const char pitchNotation2[] PROGMEM = {"D-1 "};
const char pitchNotation3[] PROGMEM = {"D#-1"};
const char pitchNotation4[] PROGMEM = {"E-1 "};
const char pitchNotation5[] PROGMEM = {"F-1 "};
const char pitchNotation6[] PROGMEM = {"F#-1"};
const char pitchNotation7[] PROGMEM = {"G-1 "};
const char pitchNotation8[] PROGMEM = {"G#-1"};
const char pitchNotation9[] PROGMEM = {"A-1 "};
const char pitchNotation10[] PROGMEM = {"A#-1"};
const char pitchNotation11[] PROGMEM = {"B-1 "};
const char pitchNotation12[] PROGMEM = {"C0  "};
const char pitchNotation13[] PROGMEM = {"C#0 "};
const char pitchNotation14[] PROGMEM = {"D0  "};
const char pitchNotation15[] PROGMEM = {"D#0 "};
const char pitchNotation16[] PROGMEM = {"E0  "};
const char pitchNotation17[] PROGMEM = {"F0  "};
const char pitchNotation18[] PROGMEM = {"F#0 "};
const char pitchNotation19[] PROGMEM = {"G0  "};
const char pitchNotation20[] PROGMEM = {"G#0 "};
const char pitchNotation21[] PROGMEM = {"A0  "};
const char pitchNotation22[] PROGMEM = {"A#0 "};
const char pitchNotation23[] PROGMEM = {"B0  "};
const char pitchNotation24[] PROGMEM = {"C1  "};
const char pitchNotation25[] PROGMEM = {"C#1 "};
const char pitchNotation26[] PROGMEM = {"D1  "};
const char pitchNotation27[] PROGMEM = {"D#1 "};
const char pitchNotation28[] PROGMEM = {"E1  "};
const char pitchNotation29[] PROGMEM = {"F1  "};
const char pitchNotation30[] PROGMEM = {"F#1 "};
const char pitchNotation31[] PROGMEM = {"G1  "};
const char pitchNotation32[] PROGMEM = {"G#1 "};
const char pitchNotation33[] PROGMEM = {"A1  "};
const char pitchNotation34[] PROGMEM = {"A#1 "};
const char pitchNotation35[] PROGMEM = {"B1  "};
const char pitchNotation36[] PROGMEM = {"C2  "};
const char pitchNotation37[] PROGMEM = {"C#2 "};
const char pitchNotation38[] PROGMEM = {"D2  "};
const char pitchNotation39[] PROGMEM = {"D#2 "};
const char pitchNotation40[] PROGMEM = {"E2  "};
const char pitchNotation41[] PROGMEM = {"F2  "};
const char pitchNotation42[] PROGMEM = {"F#2 "};
const char pitchNotation43[] PROGMEM = {"G2  "};
const char pitchNotation44[] PROGMEM = {"G#2 "};
const char pitchNotation45[] PROGMEM = {"A2  "};
const char pitchNotation46[] PROGMEM = {"A#2 "};
const char pitchNotation47[] PROGMEM = {"B2  "};
const char pitchNotation48[] PROGMEM = {"C3  "};
const char pitchNotation49[] PROGMEM = {"C#3 "};
const char pitchNotation50[] PROGMEM = {"D3  "};
const char pitchNotation51[] PROGMEM = {"D#3 "};
const char pitchNotation52[] PROGMEM = {"E3  "};
const char pitchNotation53[] PROGMEM = {"F3  "};
const char pitchNotation54[] PROGMEM = {"F#3 "};
const char pitchNotation55[] PROGMEM = {"G3  "};
const char pitchNotation56[] PROGMEM = {"G#3 "};
const char pitchNotation57[] PROGMEM = {"A3  "};
const char pitchNotation58[] PROGMEM = {"A#3 "};
const char pitchNotation59[] PROGMEM = {"B3  "};
const char pitchNotation60[] PROGMEM = {"C4  "};
const char pitchNotation61[] PROGMEM = {"C#4 "};
const char pitchNotation62[] PROGMEM = {"D4  "};
const char pitchNotation63[] PROGMEM = {"D#4 "};
const char pitchNotation64[] PROGMEM = {"E4  "};
const char pitchNotation65[] PROGMEM = {"F4  "};
const char pitchNotation66[] PROGMEM = {"F#4 "};
const char pitchNotation67[] PROGMEM = {"G4  "};
const char pitchNotation68[] PROGMEM = {"G#4 "};
const char pitchNotation69[] PROGMEM = {"A4  "};
const char pitchNotation70[] PROGMEM = {"A#4 "};
const char pitchNotation71[] PROGMEM = {"B4  "};
const char pitchNotation72[] PROGMEM = {"C5  "};
const char pitchNotation73[] PROGMEM = {"C#5 "};
const char pitchNotation74[] PROGMEM = {"D5  "};
const char pitchNotation75[] PROGMEM = {"D#5 "};
const char pitchNotation76[] PROGMEM = {"E5  "};
const char pitchNotation77[] PROGMEM = {"F5  "};
const char pitchNotation78[] PROGMEM = {"F#5 "};
const char pitchNotation79[] PROGMEM = {"G5  "};
const char pitchNotation80[] PROGMEM = {"G#5 "};
const char pitchNotation81[] PROGMEM = {"A5  "};
const char pitchNotation82[] PROGMEM = {"A#5 "};
const char pitchNotation83[] PROGMEM = {"B5  "};
const char pitchNotation84[] PROGMEM = {"C6  "};
const char pitchNotation85[] PROGMEM = {"C#6 "};
const char pitchNotation86[] PROGMEM = {"D6  "};
const char pitchNotation87[] PROGMEM = {"D#6 "};
const char pitchNotation88[] PROGMEM = {"E6  "};
const char pitchNotation89[] PROGMEM = {"F6  "};
const char pitchNotation90[] PROGMEM = {"F#6 "};
const char pitchNotation91[] PROGMEM = {"G6  "};
const char pitchNotation92[] PROGMEM = {"G#6 "};
const char pitchNotation93[] PROGMEM = {"A6  "};
const char pitchNotation94[] PROGMEM = {"A#6 "};
const char pitchNotation95[] PROGMEM = {"B6  "};
const char pitchNotation96[] PROGMEM = {"C7  "};
const char pitchNotation97[] PROGMEM = {"C#7 "};
const char pitchNotation98[] PROGMEM = {"D7  "};
const char pitchNotation99[] PROGMEM = {"D#7 "};
const char pitchNotation100[] PROGMEM = {"E7  "};
const char pitchNotation101[] PROGMEM = {"F7  "};
const char pitchNotation102[] PROGMEM = {"F#7 "};
const char pitchNotation103[] PROGMEM = {"G7  "};
const char pitchNotation104[] PROGMEM = {"G#7 "};
const char pitchNotation105[] PROGMEM = {"A7  "};
const char pitchNotation106[] PROGMEM = {"A#7 "};
const char pitchNotation107[] PROGMEM = {"B7  "};
const char pitchNotation108[] PROGMEM = {"C8  "};
const char pitchNotation109[] PROGMEM = {"C#8 "};
const char pitchNotation110[] PROGMEM = {"D8  "};
const char pitchNotation111[] PROGMEM = {"D#8 "};
const char pitchNotation112[] PROGMEM = {"E8  "};
const char pitchNotation113[] PROGMEM = {"F8  "};
const char pitchNotation114[] PROGMEM = {"F#8 "};
const char pitchNotation115[] PROGMEM = {"G8  "};
const char pitchNotation116[] PROGMEM = {"G#8 "};
const char pitchNotation117[] PROGMEM = {"A8  "};
const char pitchNotation118[] PROGMEM = {"A#8 "};
const char pitchNotation119[] PROGMEM = {"B8  "};
const char pitchNotation120[] PROGMEM = {"C9  "};
const char pitchNotation121[] PROGMEM = {"C#9 "};
const char pitchNotation122[] PROGMEM = {"D9  "};
const char pitchNotation123[] PROGMEM = {"D#9 "};
const char pitchNotation124[] PROGMEM = {"E9  "};
const char pitchNotation125[] PROGMEM = {"F9  "};
const char pitchNotation126[] PROGMEM = {"F#9 "};
const char pitchNotation127[] PROGMEM = {"G9  "};

// https://github.com/arduino/Arduino/wiki/1.6-Frequently-Asked-Questions  And, yes, it's really tricky even for experts!

const char * const pitchNotation[] PROGMEM  = {
  pitchNotation0,
  pitchNotation1,
  pitchNotation2,
  pitchNotation3,
  pitchNotation4,
  pitchNotation5,
  pitchNotation6,
  pitchNotation7,
  pitchNotation8,
  pitchNotation9,
  pitchNotation10,
  pitchNotation11,
  pitchNotation12,
  pitchNotation13,
  pitchNotation14,
  pitchNotation15,
  pitchNotation16,
  pitchNotation17,
  pitchNotation18,
  pitchNotation19,
  pitchNotation20,
  pitchNotation21,
  pitchNotation22,
  pitchNotation23,
  pitchNotation24,
  pitchNotation25,
  pitchNotation26,
  pitchNotation27,
  pitchNotation28,
  pitchNotation29,
  pitchNotation30,
  pitchNotation31,
  pitchNotation32,
  pitchNotation33,
  pitchNotation34,
  pitchNotation35,
  pitchNotation36,
  pitchNotation37,
  pitchNotation38,
  pitchNotation39,
  pitchNotation40,
  pitchNotation41,
  pitchNotation42,
  pitchNotation43,
  pitchNotation44,
  pitchNotation45,
  pitchNotation46,
  pitchNotation47,
  pitchNotation48,
  pitchNotation49,
  pitchNotation50,
  pitchNotation51,
  pitchNotation52,
  pitchNotation53,
  pitchNotation54,
  pitchNotation55,
  pitchNotation56,
  pitchNotation57,
  pitchNotation58,
  pitchNotation59,
  pitchNotation60,
  pitchNotation61,
  pitchNotation62,
  pitchNotation63,
  pitchNotation64,
  pitchNotation65,
  pitchNotation66,
  pitchNotation67,
  pitchNotation68,
  pitchNotation69,
  pitchNotation70,
  pitchNotation71,
  pitchNotation72,
  pitchNotation73,
  pitchNotation74,
  pitchNotation75,
  pitchNotation76,
  pitchNotation77,
  pitchNotation78,
  pitchNotation79,
  pitchNotation80,
  pitchNotation81,
  pitchNotation82,
  pitchNotation83,
  pitchNotation84,
  pitchNotation85,
  pitchNotation86,
  pitchNotation87,
  pitchNotation88,
  pitchNotation89,
  pitchNotation90,
  pitchNotation91,
  pitchNotation92,
  pitchNotation93,
  pitchNotation94,
  pitchNotation95,
  pitchNotation96,
  pitchNotation97,
  pitchNotation98,
  pitchNotation99,
  pitchNotation100,
  pitchNotation101,
  pitchNotation102,
  pitchNotation103,
  pitchNotation104,
  pitchNotation105,
  pitchNotation106,
  pitchNotation107,
  pitchNotation108,
  pitchNotation109,
  pitchNotation110,
  pitchNotation111,
  pitchNotation112,
  pitchNotation113,
  pitchNotation114,
  pitchNotation115,
  pitchNotation116,
  pitchNotation117,
  pitchNotation118,
  pitchNotation119,
  pitchNotation120,
  pitchNotation121,
  pitchNotation122,
  pitchNotation123,
  pitchNotation124,
  pitchNotation125,
  pitchNotation126,
  pitchNotation127
};
// what to use : lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(pitchNotation127[ num]))));

unsigned char arp_div_index;
unsigned char ui_patchbay_limits_index;

unsigned char enc_value; // general purpose value for test
unsigned char arp_on; // launch clockbox (PLAY/STOP)

unsigned char ui_SetAB;
bool ui_aSplitLearning;
bool ui_seqLatch; /* SEQ latch (Shift+F2); ArpParameters[15]; F2 blinks when on with PLAY */
static bool cc64ArpSustainActive;
static bool cc64SeqLatchActive;
static bool cc64SeqLatchPedalHeld;
unsigned char ui_aSplit;
unsigned char ui_TrspA;
unsigned char ui_TrspB;

// Encoder-parameter focus for soft keys (survives LED_ClearLayer in SoftPanel_DisplayHandler).
static enum EditButton_t arp_encoder_focus = Edit0;
static unsigned char arp_snap_page = 255;

// BPM field on ARP setup page: show numeric value while turning (and briefly after); idle shows
// external clock labels (Mid, s24, …). INT is internal clock — no separate label, show BPM when idle.
#define ARP_BPM_NUMERIC_HOLD_MS 750UL
// Keep polling SoftPanel shortly after hold ends so the LCD repaints to clock labels (Mid, …).
#define ARP_BPM_POLL_TAIL_MS 150UL
#define ARP_BPM_POLL_INTERVAL_MS 50UL
static unsigned long arp_bpm_numeric_visible_until_ms = 0;
static unsigned long arp_bpm_poll_window_end_ms = 0;

unsigned char UI_Arp_SplitModeIsFullKeybed(void)
{
  return (unsigned char)(ui_SetAB == ROUTER_SPLIT_FULL_KEYBED);
}

/* Flush hold/latch and chord stack while routing is still enabled (ReleaseLatched updates aChord). */
static void UI_Arp_DisarmArpRouting(void)
{
  if (ui_aHold)
    UI_Arp_SetHold(false);
  else if (latchCounter > 0 || cc64ArpSustainActive)
  {
    ARP_ReleaseLatchedNoteOffs(true);
    cc64ArpSustainActive = false;
    ARP_SyncHoldStackEngage();
  }
  cc64ArpSustainActive = false;
  ARP_DisarmPlayback();
}

static void UI_Arp_DisarmSeqRouting(void)
{
  UI_Seq_StopPlayback();
  if (ui_seqLatch)
    UI_Arp_SetSeqLatch(false);
  cc64SeqLatchActive = false;
  cc64SeqLatchPedalHeld = false;
  ui_seqRec = false;
  playSeqTrigger[0] = 0;
  playSeqTrigger[1] = 0;
  playSeqTrigger[3] = true;
}

static void UI_Arp_ClearSeqRoutingState(void)
{
  UI_Arp_DisarmSeqRouting();
  ui_seqPlay = false;
}

static void UI_Arp_ClearArpRoutingState(void)
{
  UI_Arp_DisarmArpRouting();
  arpRoutingEnabled = false;
}

void UI_Arp_EnforceMutualExclusiveArpSeqInFullKeybed(void)
{
  if (!UI_Arp_SplitModeIsFullKeybed())
    return;
  if ((ui_seqRec || ui_seqPlay) && arpRoutingEnabled)
    UI_Arp_ClearArpRoutingState();
}

void UI_Arp_OnArpRoutingEnabled(unsigned char enabled)
{
  if (!UI_Arp_SplitModeIsFullKeybed())
    return;
  if (enabled)
    UI_Arp_ClearSeqRoutingState();
}

void UI_Arp_OnSeqRoutingEnabled(void)
{
  if (!UI_Arp_SplitModeIsFullKeybed())
    return;
  if (ui_seqRec || ui_seqPlay)
    UI_Arp_ClearArpRoutingState();
}

/* F1/F2: ACT/PLAY (steady LED). Shift+F1/F2: hold/latch (blink). CC64: same routing as hold/latch
   via cc64* flags; does not change ui_aHold/ui_seqLatch or F1/F2 LED state. */

void UI_Arp_SetSeqLatch(bool latchOn)
{
  if (ui_seqLatch == latchOn)
    return;
  ui_seqLatch = latchOn;
  ArpParameters[device][15] = ui_seqLatch;
  ArpParametersOrig[15] = ui_seqLatch;
  if (!latchOn)
    UI_Seq_StopPlaybackFromLatch();
}

void UI_Arp_ToggleSeqLatch(void)
{
  UI_Arp_SetSeqLatch(!ui_seqLatch);
}

void UI_Arp_SetHold(bool holdOn)
{
  if (ui_aHold == holdOn)
    return;
  if (!holdOn)
    ARP_ReleaseLatchedNoteOffs(true);
  ui_aHold = holdOn;
  ArpParameters[device][4] = ui_aHold;
  ArpParametersOrig[4] = ui_aHold;
  ARP_SyncHoldStackEngage();
}

void UI_Arp_ToggleHold(void)
{
  UI_Arp_SetHold(!ui_aHold);
}

unsigned char ARP_HoldMechanismActive(void)
{
  return (unsigned char)(ui_aHold || cc64ArpSustainActive);
}

unsigned char SEQ_LatchMechanismActive(void)
{
  return (unsigned char)(ui_seqLatch || cc64SeqLatchActive);
}

void UI_Arp_ToggleArpRouting(void)
{
  if (arpRoutingEnabled)
    UI_Arp_DisarmArpRouting();
  arpRoutingEnabled = !arpRoutingEnabled;
  if (arpRoutingEnabled)
    UI_Arp_OnArpRoutingEnabled(1);
  ArpParameters[device][16] = arpRoutingEnabled;
  ArpParametersOrig[16] = arpRoutingEnabled;
}

void UI_Arp_ToggleSeqPlay(void)
{
  if (ui_seqPlay)
    UI_Arp_DisarmSeqRouting();
  ui_seqPlay = !ui_seqPlay;
  seqTick = 0;
  if (ui_seqPlay)
    UI_Arp_OnSeqRoutingEnabled();
  ArpParameters[device][17] = ui_seqPlay;
  ArpParametersOrig[17] = ui_seqPlay;
  ArpParameters[device][15] = ui_seqLatch;
  ArpParametersOrig[15] = ui_seqLatch;
}

void UI_Arp_ShiftF1Hold(void)
{
  if (!arpRoutingEnabled)
  {
    arpRoutingEnabled = true;
    UI_Arp_OnArpRoutingEnabled(1);
    ArpParameters[device][16] = arpRoutingEnabled;
    ArpParametersOrig[16] = arpRoutingEnabled;
  }
  UI_Arp_ToggleHold();
}

void UI_Arp_ShiftF2Latch(void)
{
  if (!ui_seqPlay)
  {
    ui_seqPlay = true;
    seqTick = 0;
    UI_Arp_OnSeqRoutingEnabled();
    ArpParameters[device][17] = ui_seqPlay;
    ArpParametersOrig[17] = ui_seqPlay;
  }
  UI_Arp_ToggleSeqLatch();
}

unsigned char UI_Arp_Cc64Consumed(bool pedalDown)
{
  unsigned char consumed = 0;

  if (arpRoutingEnabled)
  {
    if (pedalDown)
      cc64ArpSustainActive = true;
    else if (cc64ArpSustainActive)
    {
      ARP_ReleaseLatchedNoteOffs(true);
      cc64ArpSustainActive = false;
    }
    ARP_SyncHoldStackEngage();
    consumed = 1;
  }

  if (ui_seqPlay && !ui_seqRec)
  {
    if (pedalDown)
    {
      if (!cc64SeqLatchPedalHeld)
      {
        cc64SeqLatchActive = true;
        cc64SeqLatchPedalHeld = true;
      }
    }
    else if (cc64SeqLatchPedalHeld)
    {
      cc64SeqLatchActive = false;
      UI_Seq_StopPlaybackFromLatch();
      cc64SeqLatchPedalHeld = false;
    }
    consumed = 1;
  }

  return consumed;
}

/* Matches SEQ loop span used for playback (seqLength 0 + Param 19 unset → full row). */
static unsigned char UI_SeqEffectiveLoopLengthForDisplay(void)
{
  unsigned char denom = seqLength;
  if (denom == 0)
    denom = ArpParameters[device][19];
  if (denom == 0)
    denom = 32;
  if (denom > 32)
    denom = 32;
  return denom;
}

static void UI_PrintPitchNotationWidth4(unsigned char midiNote)
{
  if (midiNote > 127)
    midiNote = 127;
  const char *s = strcpy_P(bufferProgmem,
      (PGM_P)pgm_read_word(&(pitchNotation[midiNote])));
  unsigned char col = 0;
  for (; col < 4 && s[col]; ++col)
    lcd.print((char)s[col]);
  for (; col < 4; ++col)
    lcd.print(' ');
}

static void UI_Arp_UpdateEncoderFocusFromSelection(void)
{
  arp_encoder_focus = Edit0;
  switch (SoftPanel.Page)
  {
    case SOFT_PAGE1:
      if (SoftPanel.EditButton >= Edit1 && SoftPanel.EditButton <= Edit5)
        arp_encoder_focus = SoftPanel.EditButton;
      break;
    case SOFT_PAGE2:
      if (SoftPanel.EditButton == Edit1)
        arp_encoder_focus = Edit1;
      else if (SoftPanel.EditButton == Edit5)
        arp_encoder_focus = Edit5;
      break;
    case SOFT_PAGE3:
      if (SoftPanel.EditButton == Edit1 || SoftPanel.EditButton == Edit4)
        arp_encoder_focus = SoftPanel.EditButton;
      break;
    case SOFT_PAGE4:
      if (SoftPanel.EditButton >= Edit2 && SoftPanel.EditButton <= Edit5)
        arp_encoder_focus = SoftPanel.EditButton;
      break;
    default:
      break;
  }
}

static void UI_Arp_ApplyEncoderFocusLeds(void)
{
  unsigned char k1 = 0, k2 = 0, k3 = 0, k4 = 0, k5 = 0;
  switch (arp_encoder_focus)
  {
    case Edit1: k1 = 1; break;
    case Edit2: k2 = 1; break;
    case Edit3: k3 = 1; break;
    case Edit4: k4 = 1; break;
    case Edit5: k5 = 1; break;
    default: break;
  }
  LED_SetWriteLayer(LED_LAYER_SELECTION);
  DOUT_PinSet_Keypanel(k1, k2, k3, k4, k5, 0);
}

/////////////////////////////////////////////////////////////////////////////
//  Display Arp pages,// page 1// page 2// page 3// page 4
/////////////////////////////////////////////////////////////////////////////
void UI_Display_Arp()
{
  if (SoftPanel.Mode != Arp) return; // avoid constantly switch to arp display when editing a patch !

  if (SoftPanel.Page != arp_snap_page)
  {
    arp_snap_page = SoftPanel.Page;
    arp_encoder_focus = Edit0;
    /* Avoid carrying encoder-column focus across Arp pages (e.g. SPD key1 vs TYP key1). */
    SoftPanel.EditButton = Edit0;
    arp_bpm_numeric_visible_until_ms = 0;
    arp_bpm_poll_window_end_ms = 0;
  }

  switch (SoftPanel.Page)
  {
    case SOFT_PAGE1:
      /*
        ARP PAGE
        []  []   [ ]  []  []
        01234567890123456789
        TYP DIV MLTP GAT 8va
         up 1/32 x2   0   3
      */
      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);   // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);    // off
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);     // ON

      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        // 1st line
        lcd.setCursor(0, 0);
        lcd.print(F("TYP DIV MLTP GAT 8va"));
      }
      // 2nd line
      // motif (arp pattern)
      lcd.setCursor(0, 1);
      switch (ui_aMotif)
      {
        case 0:
          lcd.print(F("Ordr"));
          break;

        case 1:
          lcd.print(F(" Up "));
          break;

        case 2:
          lcd.print(F("Down"));
          break;

        case 3:
          lcd.print(F("Bnce"));
          break;

        case 4:
          lcd.print(F("UpDn"));
          break;

        case 5:
          lcd.print(F("Rand"));
          break;

        case 6:
          lcd.print(F("1>>3"));
          break;

        case 7:
          lcd.print(F("BncD"));
          break;

        case 8:
          lcd.print(F("DnUp"));
          break;

        case 9:
          lcd.print(F("1<<3"));
          break;

        default:
          LCD_PrintBCD2(ui_aMotif);
          break;
      }

      // ui_aSpeed :
      lcd.setCursor(4, 1);
      switch (arp_div_index) // 24PPQN (24 pulses per quarter note)
      {
        // case a : lcd.print("b/c") // (a+1) x c = 24*b
        case 0:
          //lcd.print(F("1/24")); // 0+1 x24 = 24*1
          lcd.print(F("trg "));
          break;

        case 1:
          lcd.print(F("1/12")); // (1+1) x12 = 24*1
          break;

        case 2:
          lcd.print(F("1/8 ")); // (2+1) x8 = 24*1
          break;

        case 3:
          lcd.print(F("1/6 ")); // (3+1) x6 = 24*1
          break;

        case 5:
          lcd.print(F("1/4 ")); // (5+1) x4 = 24*1
          break;

        case 7:
          lcd.print(F("1/3 ")); // (7+1) x3 = 24*1
          break;

        case 11:
          lcd.print(F("1/2 ")); // 11+1 x2 = 24*1
          break;

        case 23:
          lcd.print(F("1/1 ")); // 23+1 x1 = 24*1 // quarter note
          break;

        case 35:
          lcd.print(F("3/2 ")); // 35+1 dotted quarter note
          break;

        case 47:
          lcd.print(F("2/1 ")); // 47+1 = 24*2
          break;

        case 71:
          lcd.print(F("3/1 ")); // 71+1 = 24*3
          break;

        case 95:
          lcd.print(F("1Mes")); // 95 + 1 = 24*4
          break;

        case 191:
          lcd.print(F("2Mes")); // 191+1 = 24*8
          break;

        default:
          LCD_PrintBCD3(arp_div_index);
          break;
      }

      // multiplicate
      lcd.setCursor(9, 1);
      lcd.print(F("x"));
      LCD_PrintBCD1(ui_aMltp);

      // groove
      lcd.setCursor(13, 1);
      LCD_PrintBCD2(ui_aGate);

      // arp oct (0-3):
      lcd.setCursor(18, 1);
      LCD_PrintBCD1(ui_aOctave);
      break;

    case SOFT_PAGE2:
      /*
        ARP sequencer page (SOFT_PAGE2).
        SPD = clock div (KEY1 + encoder). REC / PLAY = record & play (KEY2/3).
        PLAY column: play glyphs when armed; latch = F2 LED blink only (no LCD tag).
        NOTE = Rest / Tie / pitch (4 chars, cols 13–16) while rec/play; idle blanks.
        Len: idle=Arp[19] (0 empty); REC=seqRecStep; PLAY= cur/total e.g. 4/32 (cols 15–19); R/T 3ch during play.
      */

      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);   // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);    // off
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);     // ON
      DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);
      // 1st line
      if (SoftPanel.IsNewPage)
      {
        LCD_Clear(); //
        lcd.setCursor(0, 0);
        lcd.print(F("SPD REC PLAY NOTE LN"));
      }

      // 2nd line
      lcd.setCursor(0, 1);
      switch (seqSpeed)
      {
        case 0:
          lcd.print(F("trg "));
          break;

        case 1:
          lcd.print(F("1/6 "));
          break;

        case 3:
          lcd.print(F("1/4 "));
          break;

        case 4:
          lcd.print(F("1/3 "));
          break;

        case 6:
          lcd.print(F("1/2 "));
          break;

        case 8:
          lcd.print(F("3/2 "));
          break;

        case 12: // gate+gate = 12+12 = 24 ppqn
          lcd.print(F("1/1 "));
          break;

        case 24:
          lcd.print(F("2/1 "));
          break;

        case 48:
          lcd.print(F("4/1 "));
          break;

        case 96:
          lcd.print(F("8/1 "));
          break;

        case 192:
          lcd.print(F("16/1"));
          break;

        default:
          LCD_PrintBCD3(seqSpeed);
          lcd.print(F(" "));
          break;
      }
      /* REC column (4 chars): step while rec/play; "End" when buffer full; idle dots. */
      lcd.setCursor(4, 1);
      if (ui_seqRec && seqRecStep > 31)
        lcd.print(F("End "));
      else if (ui_seqRec)
      {
        lcd.print(F("o"));
        LCD_PrintBCD2(seqRecStep);
        lcd.print(F(" ")); /* fixed 4 cols: o + BCD2(<=31) + pad */
      }
      else if (ui_seqPlay)
      {
        lcd.print(F(">"));
        LCD_PrintBCD2(seqPlayStep);
        lcd.print(F(" "));
      }
      else
        lcd.print(F(" .  "));

      lcd.setCursor(8, 1);
      if (ui_seqPlay)
      {
        lcd.write(254);
        lcd.write((byte)0);
        lcd.write(254);
        lcd.write(254);
      }
      else
        lcd.print(F(" .  "));

      /* NOTE column: max 4 chars (13–16) so LN column is never overwritten. */
      lcd.setCursor(13, 1);
      if (ui_seqRec && seqRecStep > 31)
        lcd.print(F("    "));
      else if (ui_seqRec && seqRecStep >= 1 && seqRecStep <= 31)
      {
        unsigned char typ = sequence[seqRecStep - 1][1];
        if (typ == 0)
          lcd.print(F("Rst "));
        else if (typ == 128)
          lcd.print(F("Tie "));
        else
        {
          const char *s = strcpy_P(bufferProgmem,
              (PGM_P)pgm_read_word(&(pitchNotation[sequence[seqRecStep - 1][0]])));
          for (unsigned char i = 0; i < 4 && s[i]; ++i)
            lcd.print((char)s[i]);
        }
      }
      else if (ui_seqPlay)
      {
        /* NOTE during PLAY: output pitch (transpose/trigger) when trigger holds a sounding note; else stored step. */
        lcd.setCursor(13, 1);
        lcd.print(F("    "));
        lcd.setCursor(13, 1);
        unsigned char typ = sequence[seqPlayStep][1];
        if (typ == 0)
          lcd.print(F("Rst "));
        else if (seqTriggerActive && seqLastSoundingNote != 255)
          UI_PrintPitchNotationWidth4(seqLastSoundingNote);
        else if (typ == 128)
          lcd.print(F("Tie "));
        else
          UI_PrintPitchNotationWidth4(sequence[seqPlayStep][0]);
      }
      else
        lcd.print(F("    "));

      /* Pad NOTE cell to 4 chars when pitch name is shorter than 4 (rec only). */
      if (ui_seqRec && seqRecStep >= 1 && seqRecStep <= 31
          && sequence[seqRecStep - 1][1] != 0 && sequence[seqRecStep - 1][1] != 128)
      {
        unsigned char slen = 0;
        while (slen < 16 && bufferProgmem[slen])
          ++slen;
        unsigned char pcount = (slen > 4) ? 4 : slen;
        for (; pcount < 4; ++pcount)
          lcd.print(' ');
      }

      if (ui_seqPlay)
      {
        /* LN during PLAY: show loop length only (cols 18–19), keep NOTE at cols 13–16. */
        unsigned char denom = UI_SeqEffectiveLoopLengthForDisplay();

        /* Clear cols 17–19, then render PLAY length in cols 18–19. */
        lcd.setCursor(17, 1);
        lcd.print(F("   "));
        lcd.setCursor(18, 1);
        LCD_PrintBCD2(denom);
      }
      else
      {
        /* Clear LN zone (18–19) for rec/idle, then print value under LN header. */
        lcd.setCursor(18, 1);
        lcd.print(F("  "));
        lcd.setCursor(18, 1);
        {
          unsigned char lenvis;
          if (ui_seqRec)
          {
            lenvis = seqRecStep;
            if (lenvis > 32)
              lenvis = 32;
          }
          else
            lenvis = UI_SeqEffectiveLoopLengthForDisplay();
          LCD_PrintBCD2(lenvis);
        }
      }
      break;

    case SOFT_PAGE3:
      /*
        ARP PAGE
        []  []   [ ]  []  []
        01234567890123456789
        BPM ACT THRU GRV
        120  *   Yes  0
        Hold = Shift+F1 + F1 LED; no HLD column. CC64 sustain = routing only.
      */

      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);   // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);    // off
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);     // ON

      if (SoftPanel.IsNewPage)
      {
        //1st line
        LCD_Clear();
        LCD_CursorSet(0 + LCD_Offset);
        lcd.print(F("BPM ACT THRU GRV    "));
      }

      // BPM column: numeric while encoder is used (short hold), else clock mode for external
      // clocks (Mid, s24, …). INT = internal clock: no mode label, show BPM when idle.
      lcd.setCursor(0, 1);
      {
        unsigned long now = millis();
        unsigned char show_bpm_numeric =
            (now < arp_bpm_numeric_visible_until_ms) || (systmClock == INTCLK);
        if (show_bpm_numeric)
        {
          LCD_PrintBCD3(bpm);
          lcd.print(F(" "));
        }
        else
        {
          switch (systmClock)
          {
            case MIDCLK:
              lcd.print(F("Mid "));
              break;
            case S24CLK:
              lcd.print(F("s24 "));
              break;
            case TRGCLK:
              lcd.print(F("Trg "));
              break;
            case MTRGCLK:
              lcd.print(F("mTg "));
              break;
            default:
              lcd.print(F("--- "));
              break;
          }
        }
      }

      lcd.setCursor(4, 1); // activate the arp router
      if (arpRoutingEnabled)
      {
        lcd.print(F(" *  "));
      }
      else
      {
        lcd.print(F(" .  "));
      }

      lcd.setCursor(9, 1); // THRU
      if (arp_send_notes)
      {
        lcd.print(F("Yes "));
      }
      else
      {
        lcd.print(F("No  "));
      }

      lcd.setCursor(14, 1); // Groove
      lcd.print(ui_aGroove, DEC);
      lcd.print(F(" "));

      break;

    case SOFT_PAGE4: // SAVE and LOAD Arp Pattern + send notes to core out
      /*
        ARP PAGE
        []  []   [ ]  []  []
        01234567890123456789
        MOD SPLT TrA TrS SEQ
        MOD cycles AxS, A/S, S/A (AxS = full keybed, ARP xor SEQ).
      */
      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);   // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);    // off
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);     // ON
      DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);
      // 1st line
      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("MOD SPLT TrA TrS SEQ"));
      }
      // 2nd line
      lcd.setCursor(0, 1);
      if (ui_SetAB == ROUTER_SPLIT_FULL_KEYBED)
        lcd.print(F("AxS "));
      else if (ui_SetAB == ROUTER_SPLIT_ARP_BELOW_SPLIT)
        lcd.print(F("A/S "));
      else
        lcd.print(F("S/A "));

      lcd.setCursor(4, 1);
      if (ui_SetAB == ROUTER_SPLIT_FULL_KEYBED)
        lcd.print(F("--- "));
      else
      {
        lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(pitchNotation[ui_aSplit]))));
        lcd.print(F(" "));
      }

      lcd.setCursor(9, 1);
      LCD_Display7BitSigned(ui_TrspA - 3);
      lcd.print(F(" "));

      lcd.setCursor(13, 1);
      LCD_Display7BitSigned(ui_TrspB - 3);
      lcd.print(F(" "));

      lcd.setCursor(17, 1);
      LCD_PrintBCD2(seqNbr);
      lcd.print(F(" "));

      break;

    case SOFT_PAGE5: // chord memory
      /*
        ARP PAGE
        []  []   [ ]  []  []
        01234567890123456789
        CHORDS   cm1 cm2 cm3
        set cln   *   o   o
      */
      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);   // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);    // off
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);
      DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);
      // 1st line
      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("CHORDS   cm1 cm2 cm3"));
      }
      // 2nd line
      lcd.setCursor(0, 1);
      lcd.print(F("Rec      "));

      // mem1
      lcd.setCursor(9, 1);
      if (currentChords == CHORDS_MEM1 && learningChord) {
        lcd.print(F(" o "));
      } else if (currentChords == CHORDS_MEM1 ) {
        lcd.print(F(" * "));
      } else {
        lcd.print(F(" . "));
      }

      // mem2
      lcd.setCursor(13, 1);
      if (currentChords == CHORDS_MEM2 && learningChord) {
        lcd.print(F(" o "));
      } else if (currentChords == CHORDS_MEM2) {
        lcd.print(F(" * "));
      } else {
        lcd.print(F(" . "));
      }

      // mem3
      lcd.setCursor(17, 1);
      if (currentChords == CHORDS_MEM3 && learningChord) {
        lcd.print(F(" o "));
      } else if (currentChords == CHORDS_MEM3) {
        lcd.print(F(" * "));
      } else {
        lcd.print(F(" . "));
      }

#if DEBUG_CHORDM
        Serial.print(F("learningChord = ")); if(learningChord == true) Serial.println(F("vrai")); if(learningChord == false) Serial.println(F("faux"));
        Serial.print(F("currentChords = ")); Serial.println(currentChords,DEC); 
#endif
      break;

    default: break;
  }

  UI_Arp_ApplyEncoderFocusLeds();
}

// Called from Display_Tick: after the BPM encoder stops, millis() passes the hold deadline but
// nothing requests a redraw; throttle SoftPanel refreshes until the LCD can switch back to clock labels.
void UI_Arp_PollBpmDisplay(void)
{
  if (SoftPanel.Mode != Arp || SoftPanel.Page != SOFT_PAGE3)
    return;
  if (systmClock == INTCLK)
    return;
  unsigned long now = millis();
  if (now >= arp_bpm_poll_window_end_ms)
    return;
  static unsigned long last_poll_ms;
  if ((unsigned long)(now - last_poll_ms) < ARP_BPM_POLL_INTERVAL_MS)
    return;
  last_poll_ms = now;
  if (!UI_TempMessageActive())
    SoftPanel_DisplayHandler();
}

/////////////////////////////////////////////////////////////////////////////
//  Configure Arp pages
/////////////////////////////////////////////////////////////////////////////
void UI_Handle_Arp()
{
  // functions available to each page :
  switch (SoftPanel.Button)
  {
    case SOFT_EDIT_F1:
      if (Shift)
        UI_Arp_ShiftF1Hold();
      else
        UI_Arp_ToggleArpRouting();
      break;

    case SOFT_EDIT_F2:
      if (Shift)
        UI_Arp_ShiftF2Latch();
      else
        UI_Arp_ToggleSeqPlay();
      break;

    case DIN_ARP:
      if (Shift)
        SendSingleArpData(INTERFACE_SERIAL3, uPatch[device]);
      break;
  }

  if (SoftPanel.Page == SOFT_PAGE3) ////////////////// arp page 3 : arp setup //////////////
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE: // next page
        SoftPanel.Page = SOFT_PAGE4;
        break;

      case SOFT_EDIT_2: // AB cfg
        if (arpRoutingEnabled)
          UI_Arp_DisarmArpRouting();
        arpRoutingEnabled = !arpRoutingEnabled;
        if (arpRoutingEnabled)
          UI_Arp_OnArpRoutingEnabled(1);
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3:  // THRU
        arp_send_notes = !arp_send_notes;
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4: // swing time
        // SEE BELOW
        break;

      default:
        break;
    }

    switch (SoftPanel.EditButton)
    {
      case Edit4:
        SetEncoderValueARP(&ui_aGroove, 127);
        // rules:
        if (ui_aGate > 0 && ui_aGroove > (ui_aGate - 1))
          ui_aGroove = ui_aGate - 1;
        if (ui_aGroove == 255)
        {
          ui_aGroove = 0;
          ui_aGate = 1;
        }
        break;

      case Edit1:
        // Saturating BPM: SetEncoderValueARP only moves when 0 < bpm < BPM_Max, so out-of-range
        // values (e.g. 0 or 255 from storage) would ignore the encoder entirely.
        if (bpm < BPM_min)
          bpm = BPM_min;
        else if (bpm > BPM_Max)
          bpm = BPM_Max;
        if (SoftPanel.EncoderValue != 0)
        {
          int v = (int)bpm + (int)SoftPanel.EncoderValue;
          if (v < (int)BPM_min)
            v = BPM_min;
          if (v > (int)BPM_Max)
            v = BPM_Max;
          bpm = (unsigned char)v;
          uClock.setTempo(bpm);
          {
            unsigned long t = millis();
            arp_bpm_numeric_visible_until_ms = t + ARP_BPM_NUMERIC_HOLD_MS;
            arp_bpm_poll_window_end_ms = t + ARP_BPM_NUMERIC_HOLD_MS + ARP_BPM_POLL_TAIL_MS;
          }
        }
        break;

      default:
        break;
    }
  }
  else if (SoftPanel.Page == SOFT_PAGE1) /////////////// arp page1 : ARP ///////////////////
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE2; // go to seq page2
        break;

      default:
        break;
    }

    switch (SoftPanel.EditButton)
    {
      case Edit1:
        SetEncoderValueARP(&ui_aMotif, 5);
        break;

      case Edit2:
        SetEncoderValueARP(&arp_div_index, 13);
        break;

      case Edit3:
        SetEncoderValueARP(&ui_aMltp, 4);
        if (ui_aMltp < 1)
          ui_aMltp = 1;
        break;

      case Edit4:
        SetEncoderValueARP(&ui_aGate, 127);
        break;

      case Edit5:
        SetEncoderValueARP(&ui_aOctave, 3);
        break;

      default:
        break;

        ui_aSpeedGateGrooveLimits();
        if (ui_aOctave > 5)
          ui_aOctave = 1;
    }
    // rules :
    if (arp_div_index == 255) arp_div_index = 0;
    if (ui_aGate < 0) ui_aGate = 0;
    if (ui_aGate > arp_div_index) ui_aGate = arp_div_index;
    if (ui_aGroove < 0)
      ui_aGroove = 0;
    if (ui_aGate > 0 && ui_aGroove > (ui_aGate - 1))
      ui_aGroove = ui_aGate - 1;

  }
  else if (SoftPanel.Page == SOFT_PAGE4) ////////////////////// arp page4 : transpose, load ////////////////////
  { // pattern saved in ext eeprom

    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE5; // go to chord page
        break;

      case SOFT_EDIT_INC: //
        break;

      case SOFT_EDIT_DEC: //
        break;

      case SOFT_EDIT_1:
        ui_SetAB = (unsigned char)((ui_SetAB + 1u) % 3u);
        ArpParameters[device][5] = ui_SetAB;
        if (UI_Arp_SplitModeIsFullKeybed())
          UI_Arp_EnforceMutualExclusiveArpSeqInFullKeybed();
        SoftPanel_AckSoftKeyActivity();
        break;

      default:
        break;
    }

    switch (SoftPanel.EditButton)
    {

      case Edit2:
        SetEncoderValueARP(&ui_aSplit, 127);

        // here we could implement a midi learn of the pitch for split (only by NoteOn msg)
        ui_aSplitLearning = true;
        break;

      case Edit3:
        SetEncoderValueARP(&ui_TrspA, 6);
        break;

      case Edit4:
        SetEncoderValueARP(&ui_TrspB, 6);
        break;

      case Edit5:
        SetEncoderValueARP(&seqNbr, SEQ_PRESET_ENCODER_MAX);
        if (seqNbr > SEQ_PRESET_ENCODER_MAX)
          seqNbr = SEQ_PRESET_ENCODER_MAX;
        DefaultSeq_Load(seqNbr);
        ArpParameters[device][9]  = seqNbr;
        ArpParameters[device][19] = seqLength;
        UI_Display_Arp();
        break;

      default:
        break;
    }
  }
  else if (SoftPanel.Page == SOFT_PAGE2) //////////////////////////////////// arp page : SEQ ////////////////////////
  {
    switch (SoftPanel.EditButton)
    {
      case Edit1:
        SetEncoderValueARP(&seqSpeed, 96);
        if (seqSpeed == 0)
          seqSpeed = 1;
        UI_Display_Arp();
        break;

      case Edit5:
        if (!ui_seqRec && !ui_seqPlay)
        {
          SetEncoderValue(&seqLength, 32);
          if (seqLength > 32)
            seqLength = 32;
          ArpParameters[device][19] = seqLength;
          UI_Display_Arp();
        }
        break;

      default:
        break;
    }

    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE3;
        break;

      case SOFT_EDIT_1: //
        // rules (range)
        {
          unsigned char before = seqSpeed;
          if (seqSpeed == 0)
            seqSpeed = 1;
          if (seqSpeed > 96)
            seqSpeed = 96;
          if (before != seqSpeed)
            SoftPanel_AckSoftKeyActivity();
        }
        break;

      case SOFT_EDIT_2: //
        /* REC off: commit length from take (same as KEY3 stop path). REC on: Init only then. */
        if (ui_seqRec)
        {
          if (seqRecStep > 0)
            seqLength = seqRecStep;
          else
            seqLength = 0;
          if (seqLength > 32)
            seqLength = 32;
          ArpParameters[device][19] = seqLength;
        }
        else
          Init_Seq();
        ui_seqRec = !ui_seqRec;
        if (ui_seqRec)
          UI_Arp_OnSeqRoutingEnabled();

#if DEBUG_SEQ
        Serial.print(F("systmClock = ")); Serial.println(systmClock, DEC);
        Serial.print(F("ui_seqRec = ")); Serial.println(ui_seqRec, DEC);
        Serial.print(F("ui_seqPlay = ")); Serial.println(ui_seqPlay, DEC);
#endif
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_3: // stop record sequence & play/stop sequence
        {
          const unsigned char was_rec = ui_seqRec;
          if (was_rec)
          {
            if (seqRecStep > 0)
              seqLength = seqRecStep;
            else
              seqLength = 0;
            if (seqLength > 32)
              seqLength = 32;
            ArpParameters[device][19] = seqLength;
          }
        }
        ui_seqRec = false;
        ui_seqPlay = !ui_seqPlay;
        seqTick = 0;
        if (ui_seqPlay)
          UI_Arp_OnSeqRoutingEnabled();

#if DEBUG_SEQ
        Serial.print(F("systmClock = ")); Serial.println(systmClock, DEC);
        Serial.print(F("ui_seqRec = ")); Serial.println(ui_seqRec, DEC);
        Serial.print(F("ui_seqPlay = ")); Serial.println(ui_seqPlay, DEC);
#endif
        SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_4:
        // silence if shift = 0 , Tie if Shift = 128 (only while recording)
        Insert_SeqRest(Shift << 7);
        if (ui_seqRec)
          SoftPanel_AckSoftKeyActivity();
        break;

      case SOFT_EDIT_5:
        DefaultSeq_Load(seqNbr);
        ArpParameters[device][9]  = seqNbr;
        ArpParameters[device][19] = seqLength;
        /* No Ack: keep Edit5 armed for encoder length edit when idle. */
        break;

      case SOFT_EDIT_INC: // increment
        if (ui_seqRec)
        {
          ++seqRecStep;
          if (seqRecStep > 32)
            seqRecStep = 0;
          seqLength = seqRecStep;
          UI_Display_Arp();
        }
        if (ui_seqPlay)
        {
          skipSeqStep = +1;
          if (seqLength > 0 && seqPlayStep > seqLength)
            seqPlayStep = 0;
          UI_Display_Arp();
        }
        break;

      case SOFT_EDIT_DEC: // decrement
        if (ui_seqRec)
        {
          --seqRecStep;
          if (seqRecStep == 255)
            seqRecStep = 0;
          seqLength = seqRecStep;
          UI_Display_Arp();
        }
        if (ui_seqPlay)
        {
          skipSeqStep = -1;
          if (seqPlayStep == 255)
            seqPlayStep = (seqLength > 0) ? (unsigned char)(seqLength - 1) : 0;
          UI_Display_Arp();
        }
        break;

#if DEBUG_SEQ
        Serial.print(F("systmClock = ")); Serial.println(systmClock, DEC);
        Serial.print(F("ui_seqRec = ")); Serial.println(ui_seqRec, DEC);
        Serial.print(F("ui_seqPlay = ")); Serial.println(ui_seqPlay, DEC);
#endif

    }
    if (SoftPanel.Button != 255 && SoftPanel.Button != DIN_PAGE &&
        SoftPanel.Button >= SOFT_EDIT_1 && SoftPanel.Button <= SOFT_EDIT_5)
      app_flags.Display_DIN_Req = 1;
  }
  else if (SoftPanel.Page == SOFT_PAGE5) ////////////////////////////////////  page5 : CHORDS ///////////////////PAGE5)
  {
    switch (SoftPanel.Button)
    {
      case SOFT_EDIT_1:
        CLEAN_CHORD(currentChords);
        learningChord = true;
        SoftPanel_AckSoftKeyActivity();
        break;
      //case SOFT_EDIT_2: learningChord = false; CLEAN_CHORD(currentChords); /*currentChords == CHORDS_MEM0;*/ break;

      case SOFT_EDIT_3:
        if (currentChords == CHORDS_MEM1) currentChords = CHORDS_MEM0; else currentChords = CHORDS_MEM1;
        SoftPanel_AckSoftKeyActivity();
        break;
      case SOFT_EDIT_4:
        if (currentChords == CHORDS_MEM2) currentChords = CHORDS_MEM0; else currentChords = CHORDS_MEM2;
        SoftPanel_AckSoftKeyActivity();
        break;
      case SOFT_EDIT_5:
        if (currentChords == CHORDS_MEM3) currentChords = CHORDS_MEM0; else currentChords = CHORDS_MEM3;
        SoftPanel_AckSoftKeyActivity();
        break;

      case DIN_PAGE:
        break;

      default: break;
    }
  }
  else
  {
    // nope
  }

  UI_Arp_UpdateEncoderFocusFromSelection();

  // rules between speed gate and groove
  ui_aSpeedGateGrooveLimits();
}

///////////////////////////////////////////////////////////////////////////////////
// rules between speed gate and groove
///////////////////////////////////////////////////////////////////////////////////
void ui_aSpeedGateGrooveLimits()
{
  if (arp_div_index > 13) arp_div_index = 13;
  ui_aSpeed = arp_div[arp_div_index];

#if DEBUG_ARP
  Serial.println(F("ui_aSpeedGateGrooveLimits() happened"));
#endif
}

///////////////////////////////////////////////////////////////////////////////////
// Clear ARP/SEQ transport; does not load patch parameters from bankstick.
///////////////////////////////////////////////////////////////////////////////////
void UI_Arp_ResetRuntime(void)
{
  if (arpRoutingEnabled)
    UI_Arp_DisarmArpRouting();
  else
    ARP_DisarmPlayback();

  ui_aHold = false;
  cc64ArpSustainActive = false;

  Active_Arp(false);

  arpRoutingEnabled = false;

  UI_Arp_DisarmSeqRouting();
  ui_seqLatch = false;
  ui_seqPlay = false;
  ArpParameters[device][4] = ui_aHold;
  ArpParametersOrig[4] = ui_aHold;
}

void Reset_UI_ARP(void)
{
  UI_Arp_ResetRuntime();
}

/////////////////////////////////////////////////////////////////////////////
//  Sets an unsigned value with saturation at zero and max.
//  Returns 0 if no change was made
/////////////////////////////////////////////////////////////////////////////
char SetEncoderValueARP(unsigned char *value, unsigned char max)
{
  if ((*value > 0 && *value < max) || (*value == 0 && SoftPanel.EncoderValue == 1) || (*value == max && SoftPanel.EncoderValue < 0))
  {
    *value += SoftPanel.EncoderValue;
    //    if (Shift)
    //      *value = *value + 9;

    if (arp_div_index > 13) arp_div_index = 13;
    ui_aSpeed = arp_div[arp_div_index];

    return 1;
  }
  else
    return 0;
}

/////////////////////////////////////////////////////////////////////////////
//  Sets an unsigned value with saturation at zero and max.
//  Returns 0 if no change was made
/////////////////////////////////////////////////////////////////////////////
int SetEncoderValue2ARP(unsigned int *value, unsigned int max)
{
  if ((*value > 0 && *value < max) || (*value == 0 && SoftPanel.EncoderValue == 1) || (*value == max && SoftPanel.EncoderValue < 0))
  {
    *value += SoftPanel.EncoderValue;

    if (arp_div_index > 13) arp_div_index = 0;
    if (arp_div_index == 255) arp_div_index = 13;
    ui_aSpeed = arp_div[arp_div_index];

    return 1;
  }
  else
    return 0;
}

/////////////////////////////////////////////////////////////////////////////
//
/////////////////////////////////////////////////////////////////////////////
char SetEncoderValue3ARP(char *value)
{
  if (SoftPanel.EncoderValue < 0)
  {
    *value += SoftPanel.EncoderValue;
    return -1;
  }

  if (SoftPanel.EncoderValue > 0)
  {
    *value += SoftPanel.EncoderValue;
    return 1;
  }
  else return 0;
}
