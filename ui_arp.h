#ifndef ui_arp_h
#define ui_arp_h

extern unsigned char ui_SetAB;
extern bool ui_aSplitLearning;
extern unsigned char ui_aSplit;
extern unsigned char ui_TrspA;
extern unsigned char ui_TrspB;
extern bool ui_seqLatch;

void UI_Display_Arp(void);
void UI_Handle_Arp(void);
void UI_Arp_PollBpmDisplay(void);
void ui_aSpeedGateGrooveLimits(void);
unsigned char UI_Arp_SplitModeIsFullKeybed(void);
void UI_Arp_EnforceMutualExclusiveArpSeqInFullKeybed(void);
void UI_Arp_OnArpRoutingEnabled(unsigned char enabled);
void UI_Arp_OnSeqRoutingEnabled(void);
void UI_Arp_ResetRuntime(void);
void UI_Arp_SyncPresetSelToLastUsed(void); /* boot: point hub selection at recalled ARP/SEQ slots */
void Reset_UI_ARP(void);
/* Persisted UI flags (bankstick); LED feedback in LivePanel_BlinkLEDs. */
void UI_Arp_SetSeqLatch(bool latchOn);
void UI_Arp_ToggleSeqLatch(void);
void UI_Arp_SetHold(bool holdOn);
void UI_Arp_ToggleHold(void);
void UI_Arp_ToggleArpRouting(void);  /* F1: ACT */
void UI_Arp_ToggleSeqPlay(void);     /* F2: PLAY */
void UI_Arp_ShiftF1Hold(void);       /* ensure ACT, toggle hold */
void UI_Arp_ShiftF2Latch(void);      /* ensure PLAY, toggle latch */
unsigned char ARP_HoldMechanismActive(void);   /* ui_aHold || CC64 sustain */
unsigned char SEQ_LatchMechanismActive(void);  /* ui_seqLatch || CC64 latch */
unsigned char UI_Arp_Cc64Consumed(bool pedalDown);

#endif
