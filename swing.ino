#include "swing.h"
#include "arp.h"
#include "seq.h"

unsigned char ui_swing = 0;

static bool swingOffBeat[2];
static unsigned long swingLastGateRiseMs;
static unsigned char swingGateEdgeIndex;
static bool swingGateRisePending;
static unsigned long swingGateRiseDueMs;

#define SWING_GATE_INTERVAL_MIN_MS 20UL
#define SWING_GATE_INTERVAL_MAX_MS 60000UL

/* Roger Linn pair-preserving shuffle: ui_swing 0..100 maps the first note of each pair to
   50%..66.7% of the pair duration (straight .. triplet). Second note gets the remainder so
   pair length stays 2*basePeriod ticks — bar length and BPM stay stable.

   @ 24 PPQN, basePeriod=6 (1/16):  0% → 6+6   50% → ~7+5   100% → 8+4 */
#define SWING_FIRST_PERMILLE_STRAIGHT 500U
#define SWING_FIRST_PERMILLE_TRIPLET  667U

static unsigned int Swing_FirstNotePermille(void)
{
  return SWING_FIRST_PERMILLE_STRAIGHT
         + ((unsigned int)ui_swing * (SWING_FIRST_PERMILLE_TRIPLET - SWING_FIRST_PERMILLE_STRAIGHT))
           / 100U;
}

void Swing_Init(void)
{
  ui_swing = 0;
  Swing_ResetBeatPhase();
  swingLastGateRiseMs = 0;
}

void Swing_ResetBeatPhase(void)
{
  swingOffBeat[SWING_ENGINE_ARP] = false;
  swingOffBeat[SWING_ENGINE_SEQ] = false;
  swingGateEdgeIndex = 0;
  swingGateRisePending = false; /* cancel Trg/mTg defer so INT/MID clock cannot inherit a late rise */
}

void Swing_ResetEnginePhase(unsigned char engine)
{
  swingOffBeat[engine & 1U] = false;
}

unsigned char Swing_AdjustStepPeriod(unsigned char basePeriod, unsigned char engine)
{
  unsigned int pairTotal;
  unsigned int firstPermille;
  unsigned int onPeriod;
  unsigned int offPeriod;
  bool offBeat;

  if (ui_swing == 0 || basePeriod == 0)
    return basePeriod;

  offBeat = swingOffBeat[engine & 1U];
  pairTotal = (unsigned int)basePeriod << 1;
  firstPermille = Swing_FirstNotePermille();
  onPeriod = (pairTotal * firstPermille + 500U) / 1000U;
  if (onPeriod == 0U)
    onPeriod = 1U;
  if (onPeriod >= pairTotal)
    onPeriod = (pairTotal > 1U) ? pairTotal - 1U : 1U;
  offPeriod = pairTotal - onPeriod;
  if (offPeriod == 0U)
  {
    offPeriod = 1U;
    onPeriod = pairTotal - 1U;
  }

  if (!offBeat)
    return (onPeriod > 255U) ? 255 : (unsigned char)onPeriod;

  return (offPeriod > 255U) ? 255 : (unsigned char)offPeriod;
}

void Swing_NotifyStepAdvanced(unsigned char engine)
{
  if (ui_swing == 0)
    return;

  swingOffBeat[engine & 1U] = !swingOffBeat[engine & 1U];
}

void Swing_OnGateRise(void)
{
  unsigned long now = millis();
  unsigned long interval = now - swingLastGateRiseMs;
  bool defer = false;

  if (ui_swing > 0 && swingGateEdgeIndex != 0
      && interval >= SWING_GATE_INTERVAL_MIN_MS
      && interval <= SWING_GATE_INTERVAL_MAX_MS)
  {
    /* Defer the second edge of each pair: delay = interval * max(0, 2*firstFraction - 1). */
    unsigned int firstPermille = Swing_FirstNotePermille();
    unsigned int deferPermille = (firstPermille * 2U > 1000U) ? (firstPermille * 2U - 1000U) : 0U;
    unsigned long deferMs = (interval * (unsigned long)deferPermille) / 1000UL;

    if (deferMs > 0UL)
    {
      swingGateRiseDueMs = now + deferMs;
      swingGateRisePending = true;
      defer = true;
    }
  }

  if (!defer)
  {
    ARP_PlayFromGateEdge(true);
    SEQ_PlayFromGateEdge(true);
  }

  swingGateEdgeIndex ^= 1U;
  if (interval >= SWING_GATE_INTERVAL_MIN_MS)
    swingLastGateRiseMs = now;
}

void Swing_OnGateFall(void)
{
  swingGateRisePending = false;
  ARP_PlayFromGateEdge(false);
  SEQ_PlayFromGateEdge(false);
}

void Swing_Service(void)
{
  if (!swingGateRisePending)
    return;

  if ((long)(millis() - swingGateRiseDueMs) >= 0)
  {
    swingGateRisePending = false;
    ARP_PlayFromGateEdge(true);
    SEQ_PlayFromGateEdge(true);
  }
}
