#ifndef arp_h 
#define arp_h

// STANDALONE ARPEGGIATOR
#define EXT_MIDI_TRIG 0x0f // = channel 16, whatever is the event
#define EXT_CV_TRIG 0x01 // trig for the arp and seq on jack J1 (+5V DC 1 ms pulse)
#define ARP_MAX_NOTES 10 /* two-hand poly; aChord[] sized to match */

extern byte mClock; // clock tick
extern unsigned int ui_aSpeed;
extern unsigned char ui_aGate;
extern unsigned char arp_div_index; 

extern const unsigned int arp_div[14];
extern const unsigned char ui_ui_aSpeed[14][5];

extern unsigned char ui_aMotif;
extern unsigned char ui_aMltp;
extern bool ui_aHold;

extern bool active_arp;
extern bool arpRoutingEnabled;
extern bool router_seq_tag;
extern bool arp_send_notes; // N2D: arp+seq notes to Core OUT; mirror of coreMirrorFlags CORE_MIRROR_ARPSEQ_NOTES (global)
extern unsigned char pattern_number;

extern unsigned char seqTick;

extern void ArpParameters_Load(unsigned char device);
void RouterSplit_MigrateArpOrigIfLegacyBankstick(unsigned char bankstick_marker_byte_127);
extern void ArpParameters_Store(unsigned char device);
extern void ArpParameters_Init(unsigned char device);
extern void ARP_GLOBAL_INIT(unsigned char device);

extern void ARP_PlayFromClockTick(void);
extern void ARP_PlayFromGateEdge(bool gateHigh);
extern void ARP_UpdateNoteStack(unsigned char pitch, unsigned char velocity, unsigned char channel, unsigned char type);
extern void ARP_ChordReleasePitch(unsigned char pitch);
extern void ARP_ChordStackAddPitch(unsigned char pitch, unsigned char velocity);
extern void ARP_ChordPreserveHoldKeysDown(unsigned char keysDownCount);
extern unsigned char ARP_HoldAwaitingNewChord(void);
extern void ARP_ClearPendingLatch(void);
extern void ARP_ClearNoteStackForHoldReplace(void);
extern unsigned char ARP_StackNoteCount(void);
extern unsigned char ARP_LatchedStackTriggerRoot(unsigned char *rootPitch, unsigned char *rootVelocity);
extern void ARP_ChordReleaseFinished(void);
extern void ARP_ChordHoldAfterTriggerOn(unsigned char holdKeysDownBefore);
extern void ARP_ChordHoldAfterTriggerReleased(void);
extern unsigned char ARP_HoldKeysDownCountForChord(void);
extern void ARP_UpdateTriggerState(byte pitch, byte velocity, byte channel, bool type);
extern void ARP_ResetChordStack(void);
extern void ARP_CaptureLatchNoteOff(byte pitch, byte velocity, byte channel);
extern void ARP_ReleaseLatchedNoteOffs(bool releaseNow);
extern void ARP_SyncHoldStackEngage(void);
extern void ARP_InitHoldStackState(void);
extern void ARP_KillLastPlayedNote(void);
extern void ARP_DisarmPlayback(void);

extern unsigned char ChordMemory_HoldEngageKeyCount(unsigned char arpStackNoteCount);

extern void Active_Arp(unsigned char state);
extern void ArpegiateOption(unsigned char device_arp, unsigned char evnt0, unsigned char evnt1, unsigned char evnt2, unsigned char option);


#endif
