#ifndef SWING_H
#define SWING_H

#define SWING_ENGINE_ARP 0
#define SWING_ENGINE_SEQ 1

/* Performance swing 0..100 (straight..max). RAM-only — not in ARP/SEQ presets or bankstick. */
extern unsigned char ui_swing;

void Swing_Init(void);

/* Both engine off-beat flags, Trg/mTg gate-edge index, and any pending deferred rise
   (boot, clock-source change in ui_cfg.ino). */
void Swing_ResetBeatPhase(void);

/* One engine only — ARP new chord, SEQ fresh trigger. Does not touch gate-edge defer. */
void Swing_ResetEnginePhase(unsigned char engine);

unsigned char Swing_AdjustStepPeriod(unsigned char basePeriod, unsigned char engine);
void Swing_NotifyStepAdvanced(unsigned char engine);
void Swing_OnGateRise(void);
void Swing_OnGateFall(void);
void Swing_Service(void);

#endif
