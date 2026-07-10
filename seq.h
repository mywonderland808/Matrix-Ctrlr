#ifndef seq_h
#define seq_h


extern unsigned char sequence[32][2]; //
extern unsigned char sequenceOrig[32][2]; //
extern const unsigned char Default_Sequence[10][32][2] ;

extern unsigned char seqOption; // false, rest or tie

extern bool ui_seqRec; // true or false, used in router.c and in ui_arp.ino
extern bool ui_seqPlay; // true or false, used in router and ui_arp
extern bool seqTriggerActive; // sequencer trigger currently active (key/gate held)
extern unsigned char seqNbr; /* legacy per-patch SEQ index (ArpParameters[9]); no UI, kept for bankstick layout */
#define SEQ_PRESET_BANKSTICK_LAYOUT_MARKER 0x2Eu /* mem_1/mem_3 patch page byte 126: seq preset encoding revision */

void SeqPreset_MigrateArpOrigIfLegacyBankstick(unsigned char bankstick_marker_byte);
extern unsigned char seqLength;
extern unsigned char seqTick;
extern unsigned char playSeqTrigger[4]; // pitch, velo, channel, option
extern bool seqTriggerKeyHeld;
extern byte seqTriggerKeyNote; // MIDI note currently holding sequencer trigger
extern byte seqLastSoundingNote; // last pitch SEQ sent NoteOn for; 255 = none currently sounding
extern unsigned char seqSpeed; // 0 - 255
extern signed char skipSeqStep;

/* SEQ play direction, stored per preset (byte 66). FWD is the default / value 0 so legacy presets
   (reserved byte = 0) keep playing forward. */
#define SEQ_DIR_FWD      0
#define SEQ_DIR_REV      1
#define SEQ_DIR_PINGPONG 2
#define SEQ_DIR_RANDOM   3
#define SEQ_DIR_COUNT    4
extern unsigned char seqPlayDir;
void SEQ_AdvancePlayStep(void);
void SEQ_ScrubCue(signed char delta);

extern void Insert_SeqRest(unsigned char param);
void UI_Seq_StopPlayback(void);
void UI_Seq_StopPlaybackFromLatch(void);
void SEQ_SuspendPlaybackForRecord(void);
void SEQ_ClearTriggerReleasePending(void);

#endif
