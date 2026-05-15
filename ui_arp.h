#ifndef ui_arp_h
#define ui_arp_h

extern unsigned char ui_SetAB;
extern bool ui_aSplitLearning;
extern unsigned char ui_aSplit;
extern unsigned char ui_TrspA;
extern unsigned char ui_TrspB;
extern bool ui_toggleSeq;

void UI_Display_Arp(void);
void UI_Handle_Arp(void);
void UI_Arp_PollBpmDisplay(void);
void ui_aSpeedGateGrooveLimits(void);
unsigned char UI_Arp_SplitModeIsFullKeybed(void);
void UI_Arp_EnforceMutualExclusiveArpSeqInFullKeybed(void);
void UI_Arp_OnArpRoutingEnabled(unsigned char enabled);
void UI_Arp_OnSeqRoutingEnabled(void);
void UI_Arp_ResetRuntime(void);
void Reset_UI_ARP(void);

#endif
