
#include "chaosmatrix.h"
#include "define.h"
#include "softpanel.h"
#include "ui_arp.h"
#include "din.h"
#include "lcd.h"
#include "arp.h"
#include "memo.h"
#include "seq.h"
#include "arpseq_presets.h"
#include "Display.h"
#include "chords.h"
#include "swing.h"

#define BPM_Max 230 // less than 255
#define BPM_min 20 // more than 0
#define ui_aGate_Max 1024
#define aMltp_MAX 4

/* ARP step period in clock ticks per arp_div_index, at 24 PPQN (quarter note = 24 ticks). This is the
   live timing table: ARP_PlayFromClockTick sets aDiv = arp_div[arp_div_index] and advances a step every
   aDiv ticks. DIV label switch on the perform page must map by INDEX (see there). Values fit unsigned
   char (aDiv/aTik), so max is the dotted whole (144). "T" = triplet, "." = dotted. */
const unsigned int arp_div[14] = { // for 24ppqn
  0,   // 0  trg  free/fastest (aTik==aDiv every tick)
  2,   // 1  32nd triplet
  3,   // 2  1/32
  4,   // 3  16th triplet
  6,   // 4  1/16
  8,   // 5  eighth triplet
  12,  // 6  1/8
  16,  // 7  quarter triplet
  24,  // 8  1/4
  36,  // 9  dotted 1/4
  48,  // 10 1/2
  72,  // 11 dotted 1/2
  96,  // 12 1/1 (whole)
  144, // 13 dotted whole
};

/* SEQ SPD musical grid. seqSpeed is stored raw (preset byte 65) as a HALF-step tick count: one step =
   2*seqSpeed ticks @ 24 PPQN (NoteOn at seqTick 0, loop reset at 2*sGate). So the note value for a
   given seqSpeed = arp_div-equivalent/2. The encoder snaps through these values instead of sweeping
   every integer 1..96 (most of which produced non-musical speeds shown as raw numbers). Kept as raw
   values (not an index) so existing SEQ presets need no migration. Mirrors arp_div minus 1/32 (3 ticks
   is not an even half-count). Labels: "T" = triplet, "." = dotted. PROGMEM: UI-only (read in
   UI_Seq_StepSpeedGrid), so no need to spend scarce RAM on it. */
const unsigned char seq_speed_div[14] PROGMEM = {
  1,   // 0  32nd triplet (2t)
  2,   // 1  16th triplet (4t)
  3,   // 2  1/16 (6t)
  4,   // 3  eighth triplet (8t)
  6,   // 4  1/8 (12t)
  8,   // 5  quarter triplet (16t)
  9,   // 6  dotted 1/8 (18t)
  12,  // 7  1/4 (24t)
  18,  // 8  dotted 1/4 (36t)
  24,  // 9  1/2 (48t)
  36,  // 10 dotted 1/2 (72t)
  48,  // 11 1/1 whole (96t)
  72,  // 12 dotted whole (144t)
  96,  // 13 2/1 two bars (192t)
};

/* Step seqSpeed one entry along the musical grid (dir = +1 / -1). Snaps a legacy off-grid value to the
   nearest grid cell at or below it first, so the very next turn lands cleanly on a musical division. */
void UI_Seq_StepSpeedGrid(signed char dir)
{
  unsigned char idx = 0;
  for (unsigned char i = 0; i < 14; ++i)
  {
    if (pgm_read_byte_near(&seq_speed_div[i]) <= seqSpeed)
      idx = i;
    else
      break;
  }
  int next = (int)idx + dir;
  if (next < 0)
    next = 0;
  if (next > 13)
    next = 13;
  seqSpeed = pgm_read_byte_near(&seq_speed_div[next]);
}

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
/* Transpose is performance-only: not stored in patches or presets, so it must default to the
   center value 3 (display maps ui_Trsp - 3, i.e. 3 => 0). Without this it boots at 0 => -3,
   since ArpParameters_Load() no longer seeds it after ARP/SEQ were decoupled from patch data. */
unsigned char ui_TrspA = 3;
unsigned char ui_TrspB = 3;

// Encoder-parameter focus for soft keys (survives LED_ClearLayer in SoftPanel_DisplayHandler).
static enum EditButton_t arp_encoder_focus = Edit0;
static unsigned char arp_snap_page = 255;

// PRESET page (SOFT_PAGE6): dual-column ARP/SEQ manager.
//   arp_preset_active_side: 0 = ARP column (K1), 1 = SEQ column (K5) — LOAD/SAVE act on it.
//   arp_preset_sel[side]: browsed slot per side (0..15). K2/K4 arm the slot-select encoder.
static unsigned char arp_preset_active_side = 0;
static unsigned char arp_preset_sel[2] = {0, 0};

static void UI_Arp_PrintPresetSlot(unsigned char side);

static void UI_Arp_HubPaintDownArrow(unsigned char column)
{
  lcd.setCursor(column, 1);
  lcd.print('[');
  lcd.write((byte)6);
  lcd.print(']');
}

static void UI_Arp_HubPaintRow1(void)
{
  if (Shift)
  {
    lcd.setCursor(0, 1);
    lcd.print(F("SAV"));
    lcd.setCursor(8, 1);
    lcd.print(F("SAV"));
  }
  else
  {
    UI_Arp_HubPaintDownArrow(0);
    UI_Arp_HubPaintDownArrow(8);
  }
  UI_Arp_HubPaintDownArrow(16);
  lcd.setCursor(4, 1);
  UI_Arp_PrintPresetSlot(0);
  lcd.setCursor(12, 1);
  UI_Arp_PrintPresetSlot(1);
}

static void UI_Arp_HubShowSaveMessage(unsigned char side)
{
  lcd.setCursor(0, 1);
  lcd.print(F("                    "));
  lcd.setCursor(0, 1);
  if (side)
  {
    lcd.print(F("SEQ slot "));
    LCD_PrintBCD2((unsigned char)(arp_preset_sel[1] + 1));
    lcd.print(F(" saved"));
  }
  else
  {
    lcd.print(F("ARP slot "));
    LCD_PrintBCD2((unsigned char)(arp_preset_sel[0] + 1));
    lcd.print(F(" saved"));
  }
  elapsedTime = 0;
}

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
  if (arpRoutingEnabled)
    ChordMemory_OnArpRoutingDisabled();

  if (ui_aHold)
    UI_Arp_SetHold(false);
  else if (latchCounter > 0 || cc64ArpSustainActive)
  {
    ARP_ReleaseLatchedNoteOffs(true);
    cc64ArpSustainActive = false;
    ARP_SyncHoldStackEngage();
  }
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
  SEQ_ClearTriggerReleasePending();
}

static void UI_Arp_ClearSeqRoutingState(void)
{
  UI_Arp_DisarmSeqRouting();
  ui_seqPlay = false;
}

/* Chord memory and SEQ are mutually exclusive; ARP may stay on (chord notes feed the arp stack). */
static void UI_Arp_DisengageSeqForChordMemory(void)
{
  UI_Arp_ClearSeqRoutingState();
  ArpParameters[device][17] = ui_seqPlay;
  ArpParametersOrig[17] = ui_seqPlay;
  app_flags.Display_DIN_Req = 1;
}

static void UI_Arp_ChordSlotToggled(unsigned char slotMem)
{
  unsigned char slotWasActive = (unsigned char)(currentChords == slotMem);

  ChordMemory_ToggleSlot(slotMem);
  if (!slotWasActive && currentChords != CHORDS_MEM0)
    UI_Arp_DisengageSeqForChordMemory();
}

static void UI_Arp_ChordBeginLearn(void)
{
  if (currentChords == CHORDS_MEM0)
    ChordMemory_SetActive(CHORDS_MEM1);

  if (currentChords != CHORDS_MEM0)
    UI_Arp_DisengageSeqForChordMemory();

  CLEAN_CHORD(currentChords);
  learningChord = true;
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
  if (!enabled)
    return;

  ChordMemory_OnArpRoutingEnabled();

  if (!UI_Arp_SplitModeIsFullKeybed())
    return;
  UI_Arp_ClearSeqRoutingState();
}

void UI_Arp_OnSeqRoutingEnabled(void)
{
  if (!(ui_seqRec || ui_seqPlay))
    return;

  ChordMemory_OnSeqRoutingEnabled();

  if (UI_Arp_SplitModeIsFullKeybed())
    UI_Arp_ClearArpRoutingState();
}

/* Activation is WYSIWYG with the ARP hub: turning ARP/SEQ on (re)loads the hub-selected preset for
   that side, so it always plays the slot shown on the hub (fixes the case where live state and the
   displayed slot had diverged — e.g. right after boot, before touching the encoder). Empty user
   slots are a no-op inside *_LoadToLive, so the "record/edit then SAVE to an empty slot" workflow
   still works (park on an empty slot while recording and activation won't clobber the take). */
static void UI_Arp_LoadSelectedArpPreset(void)
{
  ArpPreset_LoadToLive(arp_preset_sel[0]);
}

static void UI_Arp_LoadSelectedSeqPreset(void)
{
  SeqPreset_LoadToLive(arp_preset_sel[1]);
}

/* Boot: BootRecall loads the last-used ARP/SEQ slots into live state but leaves the hub selection at
   0/0. Point the hub selection at those same slots so the displayed number matches what is loaded
   (and what activation will play). */
void UI_Arp_SyncPresetSelToLastUsed(void)
{
  unsigned char arpSlot = ArpSeqPreset_LastArpSlot();
  unsigned char seqSlot = ArpSeqPreset_LastSeqSlot();
  arp_preset_sel[0] = (arpSlot < ARP_PRESET_COUNT) ? arpSlot : 0;
  arp_preset_sel[1] = (seqSlot < SEQ_PRESET_COUNT) ? seqSlot : 0;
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

  unsigned char wasHoldActive = ARP_HoldMechanismActive();

  ui_aHold = holdOn;
  ArpParameters[device][4] = ui_aHold;
  ArpParametersOrig[4] = ui_aHold;

  if (wasHoldActive && !ARP_HoldMechanismActive())
  {
    ChordMemory_OnArpHoldDisengaged();
    ARP_SyncHoldStackEngage();
    return;
  }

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
  {
    UI_Arp_LoadSelectedArpPreset();  // play the slot shown on the hub
    UI_Arp_OnArpRoutingEnabled(1);
  }
  ArpParameters[device][16] = arpRoutingEnabled;
  ArpParametersOrig[16] = arpRoutingEnabled;
}

/* Commit an in-progress recording so playback starts from the finished take. seqLength already
   tracks the true (grow-only) length; just clamp, store, and leave REC. */
static void UI_Seq_CommitRecTakeForPlay(void)
{
  if (seqLength > 32)
    seqLength = 32;
  ArpParameters[device][19] = seqLength;
  ui_seqRec = false;
}

/* On REC off: where should playback resume?
   - Normal (not latched): step 0 — audition the full take from the top (32-step workflow).
   - Latched (Shift+F2 / CC64): sync play cursor to the record cursor so a self-running loop
     continues from the edit position, consistent with latch never resetting on key release.
   Any idle scrubbed play cue (F2 on, no key) is overridden here — REC exit defines the resume point. */
static void UI_Seq_SetPlayCursorOnRecExit(void)
{
  if (SEQ_LatchMechanismActive())
  {
    unsigned char span = (seqLength == 0) ? 32 : seqLength;
    if (span == 0)
    {
      seqPlayStep = 0;
      return;
    }
    unsigned char idx = seqRecStep;
    if (idx >= span)
      idx = (unsigned char)(span - 1); /* append slot (== length) -> last step in the loop */
    seqPlayStep = idx;
  }
  else
  {
    seqPlayStep = 0;
    seqPingDir = 1;
  }
  skipSeqStep = 0;
}

/* Resize the loop to newLen (0..32) via the LN key. NON-DESTRUCTIVE: only the loop boundary moves —
   sequence[] is never overwritten — so shortening a pattern to test a section and then enlarging it
   again restores the original notes exactly. (A freshly recorded take shorter than the buffer still
   shows the leftover buffer steps past the recording until they are overwritten.)
   Keeps the live play cursor inside the new span so the step counter/notes stay valid when the loop
   is shortened during playback (mirrors SeqPlaybackSteps(): length 0 == full 32-step row). */
static void UI_Seq_SetLength(unsigned char newLen)
{
  if (newLen > 32)
    newLen = 32;
  seqLength = newLen;
  ArpParameters[device][19] = seqLength;

  unsigned char span = (newLen == 0) ? 32 : newLen;
  if (seqPlayStep >= span)
    seqPlayStep = 0;
}

void UI_Arp_ToggleSeqPlay(void)
{
  /* F2 while recording = one-press REC->PLAY handoff (K3 PLAY was removed): commit the take, leave
     REC, and make sure SEQ is ENGAGED so it plays on resume. Since REC no longer clears ui_seqPlay,
     this must not toggle an already-engaged SEQ off — always finish into PLAY. Don't reload the hub
     slot (would clobber the just-recorded take). */
  if (ui_seqRec)
  {
    UI_Seq_CommitRecTakeForPlay(); // ui_seqRec = false, commit length
    UI_Seq_SetPlayCursorOnRecExit();
    seqTick = 0;
    SEQ_ClearTriggerReleasePending();
    if (!ui_seqPlay)
    {
      ui_seqPlay = true;
      UI_Arp_OnSeqRoutingEnabled();
    }
    ArpParameters[device][17] = ui_seqPlay;
    ArpParametersOrig[17] = ui_seqPlay;
    ArpParameters[device][15] = ui_seqLatch;
    ArpParametersOrig[15] = ui_seqLatch;
    return;
  }

  unsigned char turningOn = (unsigned char)!ui_seqPlay;

  if (ui_seqPlay)
    UI_Arp_DisarmSeqRouting();

  ui_seqPlay = turningOn;
  seqTick = 0;
  if (ui_seqPlay)
  {
    UI_Arp_LoadSelectedSeqPreset(); // WYSIWYG: play the hub-selected slot
    UI_Arp_OnSeqRoutingEnabled();
    SEQ_ClearTriggerReleasePending();
  }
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
    UI_Arp_LoadSelectedArpPreset();  // enabling ARP here plays the hub-selected slot too
    UI_Arp_OnArpRoutingEnabled(1);
    ArpParameters[device][16] = arpRoutingEnabled;
    ArpParametersOrig[16] = arpRoutingEnabled;
  }
  UI_Arp_ToggleHold();
}

void UI_Arp_ShiftF2Latch(void)
{
  if (ui_seqRec)
  {
    /* Finish the take into PLAY (same handoff as F2) before toggling latch; don't reload the slot. */
    UI_Seq_CommitRecTakeForPlay();
    seqTick = 0;
    if (!ui_seqPlay)
    {
      ui_seqPlay = true;
      UI_Arp_OnSeqRoutingEnabled();
      ArpParameters[device][17] = ui_seqPlay;
      ArpParametersOrig[17] = ui_seqPlay;
    }
    UI_Arp_ToggleSeqLatch();
    UI_Seq_SetPlayCursorOnRecExit(); /* after latch toggle — latched exit syncs to record cursor */
    SEQ_ClearTriggerReleasePending();
    return;
  }
  else if (!ui_seqPlay)
  {
    ui_seqPlay = true;
    seqTick = 0;
    UI_Arp_LoadSelectedSeqPreset();  // enabling SEQ here plays the hub-selected slot too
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
    unsigned char flushChordsBeforeSync = 0;

    if (pedalDown)
      cc64ArpSustainActive = true;
    else if (cc64ArpSustainActive)
    {
      unsigned char wasHoldActive = ARP_HoldMechanismActive();
      cc64ArpSustainActive = false;
      flushChordsBeforeSync = (wasHoldActive && !ARP_HoldMechanismActive());
    }

    if (flushChordsBeforeSync)
      ChordMemory_OnArpHoldDisengaged();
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
      // Shared Setup: K2 SPL, K3 BPM are encoder-armed (K1 MOD is a toggle).
      if (SoftPanel.EditButton == Edit2 || SoftPanel.EditButton == Edit3)
        arp_encoder_focus = SoftPanel.EditButton;
      break;
    case SOFT_PAGE4:
      if (SoftPanel.EditButton == Edit1 || SoftPanel.EditButton == Edit4
          || SoftPanel.EditButton == Edit5)
        arp_encoder_focus = SoftPanel.EditButton;
      break;
    case SOFT_PAGE6:
      // K2 arms ARP slot, K4 arms SEQ slot (both drive the slot-select encoder).
      if (SoftPanel.EditButton == Edit2 || SoftPanel.EditButton == Edit4)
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

// SOFT_PAGE6 slot field: 3 chars "NN?" where ? is '*' for an empty user slot, else ' '.
// side 0 = ARP, side 1 = SEQ; slots are shown 1-based (1..16).
static void UI_Arp_PrintPresetSlot(unsigned char side)
{
  unsigned char sel    = arp_preset_sel[side ? 1 : 0];
  unsigned char number = sel + 1;
  unsigned char empty  = side ? SeqPreset_IsEmpty(sel) : ArpPreset_IsEmpty(sel);

  if (number < 10)
  {
    lcd.print(' ');
    lcd.print((char)('0' + number));
  }
  else
  {
    lcd.print((char)('0' + number / 10));
    lcd.print((char)('0' + number % 10));
  }
  lcd.print(empty ? '*' : ' ');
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
        TYP DIV MLTP GAT OCT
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
        lcd.print(F("TYP DIV MLTP GAT OCT "));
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
          lcd.print(F("Conv"));
          break;

        case 7:
          lcd.print(F("BncD"));
          break;

        case 8:
          lcd.print(F("DnUp"));
          break;

        case 9:
          lcd.print(F("Divg"));
          break;

        default:
          LCD_PrintBCD2(ui_aMotif);
          break;
      }

      /* DIV label per arp_div_index (0..13). Must key on the INDEX, not the tick count: aDiv now =
         arp_div[index] ticks {0,2,3,4,6,8,12,16,24,36,48,72,96,144} @ 24 PPQN. "T" = triplet,
         "." = dotted. The old switch keyed on tick-1 values, so most indices fell through to a raw
         number and the fractions sat on the wrong steps. */
      lcd.setCursor(4, 1);
      switch (arp_div_index)
      {
        case 0:  lcd.print(F("trg ")); break; // free/fastest
        case 1:  lcd.print(F("32T ")); break; // 2t  32nd triplet
        case 2:  lcd.print(F("1/32")); break; // 3t
        case 3:  lcd.print(F("16T ")); break; // 4t  16th triplet
        case 4:  lcd.print(F("1/16")); break; // 6t
        case 5:  lcd.print(F("1/8T")); break; // 8t  eighth triplet
        case 6:  lcd.print(F("1/8 ")); break; // 12t
        case 7:  lcd.print(F("1/4T")); break; // 16t quarter triplet
        case 8:  lcd.print(F("1/4 ")); break; // 24t
        case 9:  lcd.print(F("1/4.")); break; // 36t dotted quarter
        case 10: lcd.print(F("1/2 ")); break; // 48t
        case 11: lcd.print(F("1/2.")); break; // 72t dotted half
        case 12: lcd.print(F("1/1 ")); break; // 96t whole
        case 13: lcd.print(F("1/1.")); break; // 144t dotted whole
        default: LCD_PrintBCD3(arp_div_index); break;
      }

      // multiplicate
      lcd.setCursor(9, 1);
      lcd.print(F("x"));
      LCD_PrintBCD1(ui_aMltp);

      // gate (GAT column)
      lcd.setCursor(13, 1);
      LCD_PrintBCD2(ui_aGate);

      // arp oct (0-3):
      lcd.setCursor(18, 1);
      LCD_PrintBCD1(ui_aOctave);
      break;

    case SOFT_PAGE2:
      /*
        ARP sequencer page (SOFT_PAGE2):  SPD  REC  NOTE  R/T  LN
        K1 SPD  clock div (encoder).
        K2 REC  record toggle. Plain = arm to overdub/replace from the cursor (pattern kept);
                Shift+REC = start a fresh pattern (Init). REC off commits the take length. REC does
                NOT disengage SEQ (F2 stays on): it only suspends playback (notes released), which
                resumes on REC off if the SEQ is engaged + triggered/latched.
        K3 NOTE step readout only (cols 8–11) — PLAY moved to F2 (as ARP ON/OFF moved to F1).
                REC shows the step at the cursor; PLAY shows the sounding/stored step.
        K4      REC: R/T — insert Rest ([R]) / Tie ([T], Shift) at the cursor. Not REC (idle/play):
                DIR — cycles play direction Fwd→Rev→PnP→Rnd (forward-only, like MOD); stored per preset.
        K5 LN   loop length. LN armed (idle OR play): encoder or -/+ resize the loop non-destructively
                (only the boundary moves; re-enlarge restores notes); REC: shows the TOTAL length.
        Data keys -/+ while REC move the cursor through steps to review/replace; they do NOT change LN.
        PLAY with LN NOT armed: encoder or -/+ nudge the running play position one step (LN armed wins).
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
        lcd.print(F("SPD REC NOTE R/T  LN"));
      }

      /* SPD label by seqSpeed (raw half-step tick count; step = 2*seqSpeed ticks @ 24 PPQN). The
         encoder snaps to seq_speed_div[] so only these musical values occur; a stray legacy value
         falls through to a raw number. "T" = triplet, "." = dotted. */
      lcd.setCursor(0, 1);
      switch (seqSpeed)
      {
        case 1:  lcd.print(F("32T ")); break; // 2t
        case 2:  lcd.print(F("16T ")); break; // 4t
        case 3:  lcd.print(F("1/16")); break; // 6t
        case 4:  lcd.print(F("1/8T")); break; // 8t
        case 6:  lcd.print(F("1/8 ")); break; // 12t
        case 8:  lcd.print(F("1/4T")); break; // 16t
        case 9:  lcd.print(F("1/8.")); break; // 18t
        case 12: lcd.print(F("1/4 ")); break; // 24t
        case 18: lcd.print(F("1/4.")); break; // 36t
        case 24: lcd.print(F("1/2 ")); break; // 48t
        case 36: lcd.print(F("1/2.")); break; // 72t
        case 48: lcd.print(F("1/1 ")); break; // 96t whole
        case 72: lcd.print(F("1/1.")); break; // 144t dotted whole
        case 96: lcd.print(F("2/1 ")); break; // 192t two bars
        default: LCD_PrintBCD3(seqSpeed); lcd.print(F(" ")); break;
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

      /* NOTE column (K3, cols 8–11): step readout only — PLAY moved to F2 (like ARP ON/OFF -> F1).
         REC: the step under the cursor (the one KEY4/keyboard will replace); at the end/empty show
         "End"/"---". PLAY: the sounding/stored step. */
      lcd.setCursor(8, 1);
      if (ui_seqRec)
      {
        if (seqRecStep >= 32)
          lcd.print(F("End "));
        else if (seqLength == 0)
          lcd.print(F("--- "));
        else
        {
          unsigned char idx = (seqRecStep < seqLength) ? seqRecStep : (unsigned char)(seqLength - 1);
          if (idx > 31)
            idx = 31;
          unsigned char typ = sequence[idx][1];
          if (typ == 0)
            lcd.print(F("Rst "));
          else if (typ == 128)
            lcd.print(F("Tie "));
          else
            UI_PrintPitchNotationWidth4(sequence[idx][0]);
        }
      }
      else if (ui_seqPlay)
      {
        unsigned char idx = (seqPlayStep > 31) ? 0 : seqPlayStep;
        unsigned char typ = sequence[idx][1];
        if (typ == 0)
          lcd.print(F("Rst "));
        else if (seqTriggerActive && seqLastSoundingNote != 255)
          UI_PrintPitchNotationWidth4(seqLastSoundingNote);
        else if (typ == 128)
          lcd.print(F("Tie "));
        else
          UI_PrintPitchNotationWidth4(sequence[idx][0]);
      }
      else
        lcd.print(F("    "));

      /* K4 header + column are mode-dependent (cols 13–15). REC: header "R/T", insert Rest ([R]) /
         Tie ([T], Shift) at the cursor — [R] flips to [T] while Shift is held (discoverable). Not REC
         (idle OR play): header "DIR", K4 cycles the play direction (Fwd/Rev/PnP/Rnd) which is stored
         per SEQ preset — so pressing a note or R/T no longer double-duties here during play. */
      lcd.setCursor(13, 0);
      lcd.print(ui_seqRec ? F("R/T") : F("DIR"));

      lcd.setCursor(13, 1);
      if (ui_seqRec)
        lcd.print(Shift ? F("[T]") : F("[R]"));
      else
      {
        switch (seqPlayDir)
        {
          case SEQ_DIR_REV:      lcd.print(F("Rev")); break;
          case SEQ_DIR_PINGPONG: lcd.print(F("PnP")); break;
          case SEQ_DIR_RANDOM:   lcd.print(F("Rnd")); break;
          case SEQ_DIR_FWD:
          default:               lcd.print(F("Fwd")); break;
        }
      }

      if (ui_seqPlay)
      {
        /* LN during PLAY: length at cols 18–19 only; leaves the K4 DIR label (13–15) intact. */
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
            /* Total recorded length, independent of the cursor: -/+ browse steps without changing LN. */
            lenvis = seqLength;
            if (lenvis > 32)
              lenvis = 32;
          }
          else
            lenvis = UI_SeqEffectiveLoopLengthForDisplay();
          LCD_PrintBCD2(lenvis);
        }
      }
      break;

    case SOFT_PAGE3: // Shared Setup (ARP+SEQ): split routing and tempo
      /*
        01234567890123456789
        MOD SPL BPM
        AxS ---  120
        K1 MOD cycles AxS/A/S/S/A; K2 SPL split note; K3 BPM. TrA/TrS on SWG page.
      */
      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);   // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);    // off
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);     // ON
      DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);

      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("MOD SPL BPM       "));
      }

      // MOD (K1): split mode
      lcd.setCursor(0, 1);
      if (ui_SetAB == ROUTER_SPLIT_FULL_KEYBED)
        lcd.print(F("AxS "));
      else if (ui_SetAB == ROUTER_SPLIT_ARP_BELOW_SPLIT)
        lcd.print(F("A/S "));
      else
        lcd.print(F("S/A "));

      // SPL (K2): split note (--- when full keybed)
      lcd.setCursor(4, 1);
      if (ui_SetAB == ROUTER_SPLIT_FULL_KEYBED)
        lcd.print(F("--- "));
      else
      {
        lcd.print(strcpy_P(bufferProgmem, (PGM_P)pgm_read_word(&(pitchNotation[ui_aSplit]))));
        lcd.print(F(" "));
      }

      // BPM (K3): numeric while editing / internal clock, else external clock label
      lcd.setCursor(8, 1);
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
            case MIDCLK: lcd.print(F("Mid ")); break;
            case S24CLK: lcd.print(F("s24 ")); break;
            case TRGCLK: lcd.print(F("Trg ")); break;
            case MTRGCLK: lcd.print(F("mTg ")); break;
            default: lcd.print(F("--- ")); break;
          }
        }
      }
      break;

    case SOFT_PAGE4: // performance: swing + transpose (not stored in presets)
      /*
        01234567890123456789
        SWG         TrA TrS
         54%         0   0
        K1 SWG (col 0); K4 TrA / K5 TrS at cols 12/16 (keys 13/17).
      */
      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);
      DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);
      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("SWG "));
        lcd.setCursor(12, 0);
        lcd.print(F("TrA "));
        lcd.setCursor(16, 0);
        lcd.print(F("TrS "));
      }
      if (!UI_TempMessageActive())
      {
        lcd.setCursor(0, 1);
        if (ui_swing >= 100)
          lcd.print(F("100%"));
        else if (ui_swing >= 10)
        {
          lcd.print(' ');
          LCD_PrintBCD2(ui_swing);
          lcd.print('%');
        }
        else
        {
          lcd.print(F("  "));
          lcd.print((char)('0' + ui_swing));
          lcd.print('%');
        }
        lcd.setCursor(4, 1);
        lcd.print(F("        "));
        lcd.setCursor(12, 1);
        LCD_Display7BitSigned(ui_TrspA - 3);
        lcd.print(F(" "));
        lcd.setCursor(16, 1);
        LCD_Display7BitSigned(ui_TrspB - 3);
        lcd.print(F(" "));
      }
      break;

    case SOFT_PAGE5: // chord memory
      /*
        01234567890123456789
        CHD [1][2][3][4]
        REC  *  .  .  .
        K1 REC (col 0); K2–K5 slot toggle (cols 6/10/14/18 under bracket digit).
        Slot row: `*`=active, `.`=off, `o`=target while REC is on.
      */
      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);   // off
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);    // off
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);
      DOUT_PinSet_Keypanel(0, 0, 0, 0, 0, 0);
      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("CHD "));
        lcd.setCursor(5, 0);
        lcd.print(F("[1]"));
        lcd.setCursor(9, 0);
        lcd.print(F("[2]"));
        lcd.setCursor(13, 0);
        lcd.print(F("[3]"));
        lcd.setCursor(17, 0);
        lcd.print(F("[4]"));
      }
      if (!UI_TempMessageActive())
      {
        lcd.setCursor(0, 1);
        lcd.print(F("REC "));

        {
          static const unsigned char chordSlotCol[] = {6, 10, 14, 18};
          static const unsigned char chordSlotMem[] = {
            CHORDS_MEM1, CHORDS_MEM2, CHORDS_MEM3, CHORDS_MEM4
          };
          for (unsigned char slotIndex = 0; slotIndex < CHORD_SLOT_COUNT; ++slotIndex)
          {
            lcd.setCursor(chordSlotCol[slotIndex], 1);
            if (currentChords == chordSlotMem[slotIndex] && learningChord)
              lcd.print('o');
            else if (currentChords == chordSlotMem[slotIndex])
              lcd.print('*');
            else
              lcd.print('.');
          }
        }
      }

#if DEBUG_CHORDM
        Serial.print(F("learningChord = ")); if(learningChord == true) Serial.println(F("vrai")); if(learningChord == false) Serial.println(F("faux"));
        Serial.print(F("currentChords = ")); Serial.println(currentChords,DEC); 
#endif
      break;

    case SOFT_PAGE6: // ARP/SEQ preset HUB — the ARP landing page (dual column, auto-load on browse)
      /*
        01234567890123456789
        ARP MEM SEQ MEM CHD
        [v] 14* [v] 10  [v]   (v = DOWN-arrow glyph customChar6)
        Hub landing when the ARP button is pressed. K1/K3 `[down]` jump to ARP/SEQ detail pages;
        Shift+K1/K3 save the live preset into the displayed slot (row-1 temp message, full row cleared).
        With Shift held, row-1 K1/K3 labels show SAV instead of [v]. K5 always [v] -> CHD.
        K2/K4 arm slot browse (encoder auto-loads). K5 `[down]` jumps to CHD page. '*' = empty user slot.
      */
      DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);
      DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);

      if (SoftPanel.IsNewPage)
      {
        LCD_Clear();
        lcd.setCursor(0, 0);
        lcd.print(F("ARP MEM SEQ MEM"));
        lcd.setCursor(16, 0);
        lcd.print(F("CHD"));
      }

      if (!UI_TempMessageActive())
        UI_Arp_HubPaintRow1();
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

  if (SoftPanel.Page == SOFT_PAGE3) ///////// Shared Setup: MOD SPL BPM (both modes) /////////
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE: // terminal: last page in ARP PAGE chain
        break;

      case SOFT_EDIT_1: // MOD: cycle split mode AxS / A/S / S/A (shared ARP+SEQ routing)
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
      case Edit2: // SPL: split note (+ pitch learn via NoteOn)
        SetEncoderValueARP(&ui_aSplit, 127);
        ui_aSplitLearning = true;
        break;

      case Edit3: // BPM: global tempo. Saturating: out-of-range stored values (0/255) would
                  // otherwise ignore the encoder; clamp first, then apply the delta.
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
  else if (SoftPanel.Page == SOFT_PAGE1) /////////////// arp page1 : ARP Perform ///////////////////
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE2; // Perform -> SEQ
        break;

      default:
        break;
    }

    switch (SoftPanel.EditButton)
    {
      case Edit1:
        SetEncoderValueARP(&ui_aMotif, 9); // 0..9: Ordr Up Down Bnce UpDn Rand Conv BncD DnUp Divg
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
    }
    // rules :
    if (arp_div_index == 255) arp_div_index = 0;
    if (ui_aGate < 0) ui_aGate = 0;
    /* Gate is a tick count within the step; clamp to the step period (arp_div[] ticks), not the raw
       index (aDiv now = arp_div[index], so the old index clamp capped gate at ~13 and forced legato). */
    {
      unsigned int stepTicks = arp_div[(arp_div_index <= 13) ? arp_div_index : 0];
      if ((unsigned int)ui_aGate > stepTicks) ui_aGate = (unsigned char)stepTicks;
    }

  }
  else if (SoftPanel.Page == SOFT_PAGE2) //////////////////////////////////// arp page : SEQ ////////////////////////
  {
    switch (SoftPanel.EditButton)
    {
      case Edit1:
        /* SPD snaps through the musical grid (seq_speed_div[]) instead of sweeping every integer. */
        if (SoftPanel.EncoderValue != 0)
        {
          UI_Seq_StepSpeedGrid(SoftPanel.EncoderValue > 0 ? (signed char)1 : (signed char)-1);
          UI_Display_Arp();
        }
        break;

      case Edit5:
        /* LN: encoder resizes the loop whenever LN is armed (idle OR play). Non-destructive — only
           the loop boundary moves, so shorten-to-test then re-enlarge restores the notes. During
           PLAY the loop span changes live; UI_Seq_SetLength re-clamps the play cursor into the new
           span so the counter stays valid. Not while REC (length is grow-only there and -/+ browse
           the record cursor). */
        if (!ui_seqRec && SoftPanel.EncoderValue != 0)
        {
          /* seqLength 0 is the "unset -> full 32" sentinel; edit from the displayed 32 and never
             store 0 (min 1) so shrinking can't wrap back to a full-length loop. */
          int base = (seqLength == 0) ? 32 : (int)seqLength;
          int v = base + (int)SoftPanel.EncoderValue;
          if (v < 1)
            v = 1;
          if (v > 32)
            v = 32;
          UI_Seq_SetLength((unsigned char)v);
          UI_Display_Arp();
        }
        break;

      default:
        if (ui_seqRec)
        {
          /* REC, nothing armed: encoder browses the record cursor through existing steps (mirrors -/+).
             Forward stops at the append slot (== seqLength, capped 32); back clamps at 0. Length stays
             grow-only in REC, so this only moves the cursor, never the loop boundary. */
          if (SoftPanel.EncoderValue != 0)
          {
            int maxCur = (seqLength < 32) ? (int)seqLength : 32;
            int cur = (int)seqRecStep + (int)SoftPanel.EncoderValue;
            if (cur < 0)
              cur = 0;
            if (cur > maxCur)
              cur = maxCur;
            seqRecStep = (unsigned char)cur;
            UI_Display_Arp();
          }
        }
        else if (ui_seqPlay && SoftPanel.EncoderValue != 0)
        {
          /* PLAY, nothing armed: encoder scrubs the play position one step (mirrors -/+). Actively
             triggered -> defer to the tick boundary (skipSeqStep, relative to current, avoids stuck
             notes). Engaged but idle (no key held) -> move the cue immediately so the readout tracks
             and the idle reset can't snap it to 0. */
          signed char d = (SoftPanel.EncoderValue > 0) ? (signed char)1 : (signed char)-1;
          if (seqTriggerActive)
            skipSeqStep = d;
          else
            SEQ_ScrubCue(d);
          UI_Display_Arp();
        }
        break;
    }

    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE5; // SEQ -> CHORD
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

      case SOFT_EDIT_2: // REC toggle
        if (ui_seqRec)
        {
          /* REC off: commit the take. seqLength already tracks the true (grow-only) length, so just
             clamp and store — do NOT derive it from the cursor (would truncate after -/+ review).
             ui_seqPlay (F2 engaged) is left untouched; seqTick realign lets playback resume if the
             SEQ is engaged + triggered/latched. */
          if (seqLength > 32)
            seqLength = 32;
          ArpParameters[device][19] = seqLength;
          ui_seqRec = false;
          seqTick = 0;
          UI_Seq_SetPlayCursorOnRecExit();
          SEQ_ClearTriggerReleasePending();
        }
        else
        {
          /* Plain REC = arm to overdub/replace from step 0, keeping the current pattern + length.
             Shift+REC = start a fresh pattern (wipe to default, length 0). Entering REC does NOT
             disengage SEQ (F2 stays on): it only suspends live playback (releasing any sounding note)
             so recording is silent and playback resumes on REC off. */
          if (Shift)
            Init_Seq();
          else
            seqRecStep = 0;
          ui_seqRec = true;
          SEQ_SuspendPlaybackForRecord();
          UI_Arp_OnSeqRoutingEnabled();
        }

#if DEBUG_SEQ
        Serial.print(F("systmClock = ")); Serial.println(systmClock, DEC);
        Serial.print(F("ui_seqRec = ")); Serial.println(ui_seqRec, DEC);
        Serial.print(F("ui_seqPlay = ")); Serial.println(ui_seqPlay, DEC);
#endif
        SoftPanel_AckSoftKeyActivity();
        break;

      /* K3 PLAY removed: playback is F2 (mirrors ARP ON/OFF moving to F1). K3 is now the NOTE
         readout column only; pressing it does nothing. The REC->PLAY commit moved into
         UI_Arp_ToggleSeqPlay (F2), guarded so a fresh take is not overwritten. */

      case SOFT_EDIT_4:
        if (ui_seqRec)
        {
          /* REC: KEY4 = Rest (velocity 0); Shift+KEY4 = Tie (velocity 128 -> playback extends the
             previous note). Row-1 [R]/[T] shows the pending step live. Explicit 0/128 avoids relying
             on SHIFT_VALUE (9) truncating through (9<<7)&0xFF == 128. */
          Insert_SeqRest(Shift ? 128 : 0);
          SoftPanel_AckSoftKeyActivity();
        }
        else
        {
          /* Not REC (idle/play): cycle play direction forward-only, matching the MOD split-mode key
             (K1) convention — Shift is not a reverse-cycle anywhere in the UI. Only 4 directions, so
             any is ≤3 presses away. Ping-pong travel self-corrects in SEQ_AdvancePlayStep. Stored with
             the preset on SAVE. */
          seqPlayDir = (unsigned char)((seqPlayDir + 1u) % SEQ_DIR_COUNT);
          UI_Display_Arp();
        }
        break;

      case SOFT_EDIT_5:
        /* Idle: K5 arms the LN (length) encoder. No Ack keeps Edit5 armed. Legacy DefaultSeq_Load
           reload removed: SEQ presets now load only from the global preset hub (SOFT_PAGE6). */
        break;

      case SOFT_EDIT_INC: // increment
        if (ui_seqRec)
        {
          /* Move the record cursor forward through existing steps (review/replace). Stop at the end
             (== seqLength, the append slot). LN is NOT touched — length only grows on record. */
          if (seqRecStep < seqLength && seqRecStep < 32)
            ++seqRecStep;
          UI_Display_Arp();
        }
        else if (SoftPanel.EditButton == Edit1)
        {
          /* SPD armed: -/+ step the musical grid, mirroring the encoder. */
          UI_Seq_StepSpeedGrid((signed char)1);
          UI_Display_Arp();
        }
        else if (SoftPanel.EditButton == Edit5)
        {
          /* LN armed (idle OR play): enlarge the loop by one step (non-destructive). Takes priority
             over the play-step nudge so -/+ resize the loop instead of scrubbing the counter. From
             the 0="unset->32" sentinel, edit relative to the displayed 32. */
          unsigned char base = (seqLength == 0) ? 32 : seqLength;
          if (base < 32)
            UI_Seq_SetLength((unsigned char)(base + 1));
          UI_Display_Arp();
        }
        else if (ui_seqPlay)
        {
          /* No LN arm: scrub the play position one step forward. Triggered -> defer to the next step
             boundary (relative to current). Idle (engaged, no key) -> move the cue now. */
          if (seqTriggerActive)
            skipSeqStep = +1;
          else
            SEQ_ScrubCue(+1);
          UI_Display_Arp();
        }
        break;

      case SOFT_EDIT_DEC: // decrement
        if (ui_seqRec)
        {
          /* Move the record cursor back through existing steps; clamp at 0. LN unchanged. */
          if (seqRecStep > 0)
            --seqRecStep;
          UI_Display_Arp();
        }
        else if (SoftPanel.EditButton == Edit1)
        {
          /* SPD armed: -/+ step the musical grid, mirroring the encoder. */
          UI_Seq_StepSpeedGrid((signed char)-1);
          UI_Display_Arp();
        }
        else if (SoftPanel.EditButton == Edit5)
        {
          /* LN armed (idle OR play): shorten the loop by one step (non-destructive; tail kept in the
             buffer for re-enlarge). Priority over the play-step nudge (see INC). Never below 1 (0 is
             the "unset->32" sentinel); from 0 edit relative to the displayed 32. */
          unsigned char base = (seqLength == 0) ? 32 : seqLength;
          if (base > 1)
            UI_Seq_SetLength((unsigned char)(base - 1));
          UI_Display_Arp();
        }
        else if (ui_seqPlay)
        {
          /* No LN arm: scrub the play position one step back. Triggered -> defer to the next step
             boundary (relative to current). Idle (engaged, no key) -> move the cue now. */
          if (seqTriggerActive)
            skipSeqStep = -1;
          else
            SEQ_ScrubCue(-1);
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
        if (learningChord)
        {
          ChordLearn_Cancel();
          learningChord = false;
          SoftPanel_AckSoftKeyActivity();
        }
        else
        {
          UI_Arp_ChordBeginLearn();
          SoftPanel_AckSoftKeyActivity();
        }
        break;

      case SOFT_EDIT_2:
        UI_Arp_ChordSlotToggled(CHORDS_MEM1);
        SoftPanel_AckSoftKeyActivity();
        break;
      case SOFT_EDIT_3:
        UI_Arp_ChordSlotToggled(CHORDS_MEM2);
        SoftPanel_AckSoftKeyActivity();
        break;
      case SOFT_EDIT_4:
        UI_Arp_ChordSlotToggled(CHORDS_MEM3);
        SoftPanel_AckSoftKeyActivity();
        break;
      case SOFT_EDIT_5:
        UI_Arp_ChordSlotToggled(CHORDS_MEM4);
        SoftPanel_AckSoftKeyActivity();
        break;

      case DIN_PAGE: // CHORD -> SWG
        SoftPanel.Page = SOFT_PAGE4;
        break;

      default: break;
    }
  }
  else if (SoftPanel.Page == SOFT_PAGE4) //////////////////// page4 : SWG + TrA/TrS ////////////////////
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE:
        SoftPanel.Page = SOFT_PAGE3; // SWG -> Shared Setup
        break;

      default:
        break;
    }

    switch (SoftPanel.EditButton)
    {
      case Edit1:
        if (SoftPanel.EncoderValue != 0)
          SetEncoderValue(&ui_swing, 100);
        break;

      case Edit4:
        SetEncoderValueARP(&ui_TrspA, 6);
        break;

      case Edit5:
        SetEncoderValueARP(&ui_TrspB, 6);
        break;

      default:
        break;
    }
  }
  else if (SoftPanel.Page == SOFT_PAGE6) //////////////////// page6 : ARP/SEQ PRESET HUB (landing) ////////////////////
  {
    switch (SoftPanel.Button)
    {
      case DIN_PAGE: // hub -> Perform (PAGE: 1 -> 2 -> 5 -> 4 -> 3)
        SoftPanel.Page = SOFT_PAGE1;
        break;

      case SOFT_EDIT_1: // K1: jump to ARP detail, or Shift+K1 save ARP slot
        if (Shift)
        {
          ArpPreset_SaveFromLive(arp_preset_sel[0]);
          arp_preset_active_side = 0;
          SoftPanel.EditButton = Edit2;
          UI_Arp_HubShowSaveMessage(0);
        }
        else
        {
          SoftPanel.Page = SOFT_PAGE1;
          SoftPanel.EditButton = Edit0;
        }
        break;

      case SOFT_EDIT_3: // K3: jump to SEQ detail, or Shift+K3 save SEQ slot
        if (Shift)
        {
          SeqPreset_SaveFromLive(arp_preset_sel[1]);
          arp_preset_active_side = 1;
          SoftPanel.EditButton = Edit4;
          UI_Arp_HubShowSaveMessage(1);
        }
        else
        {
          SoftPanel.Page = SOFT_PAGE2;
          SoftPanel.EditButton = Edit0;
        }
        break;

      case SOFT_EDIT_2: // K2: arm ARP side (selects the side; does NOT load, to preserve live edits)
        // No Ack here: acking a soft-key row press outside Cfg makes SoftPanel_Handler clear
        // EditButton, cancelling the arm. Let the post-handler ack path keep Edit2 armed.
        arp_preset_active_side = 0;
        break;

      case SOFT_EDIT_4: // K4: arm SEQ side (selects the side; does NOT load; see SOFT_EDIT_2)
        arp_preset_active_side = 1;
        break;

      case SOFT_EDIT_5: // K5: jump to CHD page
        SoftPanel.Page = SOFT_PAGE5;
        SoftPanel.EditButton = Edit0;
        break;

      default:
        break;
    }

    // Encoder browses the armed side (K2=ARP / K4=SEQ) and auto-loads on change.
    if (SoftPanel.EditButton == Edit2 || SoftPanel.EditButton == Edit4)
    {
      unsigned char side    = (SoftPanel.EditButton == Edit4) ? 1 : 0;
      unsigned char maxSlot = (unsigned char)((side ? SEQ_PRESET_COUNT : ARP_PRESET_COUNT) - 1);
      unsigned char before  = arp_preset_sel[side];
      SetEncoderValue(&arp_preset_sel[side], maxSlot);
      if (arp_preset_sel[side] > maxSlot)
        arp_preset_sel[side] = maxSlot;
      arp_preset_active_side = side;

      if (arp_preset_sel[side] != before)
      {
        if (side)
          SeqPreset_LoadToLive(arp_preset_sel[1]);
        else
          ArpPreset_LoadToLive(arp_preset_sel[0]);
      }
      if (!UI_TempMessageActive())
        UI_Display_Arp();
    }
  }
  else
  {
    // nope
  }

  UI_Arp_UpdateEncoderFocusFromSelection();

  ui_aSpeedDivLimits();
}

///////////////////////////////////////////////////////////////////////////////////
// Clamp arp_div_index and mirror arp_div[] into ui_aSpeed (debug / legacy mirror).
///////////////////////////////////////////////////////////////////////////////////
void ui_aSpeedDivLimits(void)
{
  if (arp_div_index > 13) arp_div_index = 13;
  ui_aSpeed = arp_div[arp_div_index];

#if DEBUG_ARP
  Serial.println(F("ui_aSpeedDivLimits() happened"));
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
