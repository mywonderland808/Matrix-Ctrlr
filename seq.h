#ifndef seq_h
#define seq_h


extern unsigned char sequence[32][2]; //
extern unsigned char sequenceOrig[32][2]; //
extern const unsigned char Default_Sequence[10][32][2] ;

extern unsigned char seqOption; // false, rest or tie

extern bool ui_seqRec; // true or false, used in router.c and in ui_arp.ino
extern bool ui_seqPlay; // true or false, used in router and ui_arp
extern bool seqTriggerActive; // sequencer trigger currently active (key/gate held)
extern unsigned char seqNbr;
#define SEQ_PRESET_PATCH_SNAPSHOT 0 /* Encoder ARP page SEQ column: patch RAM snapshot (sequenceOrig + ArpParametersOrig[19] length) */
#define SEQ_PRESET_ENCODER_MAX 10   /* Encoder span 0..10: 0 = snapshot; 1..10 = factory rows flash [0..9] */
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

extern void Insert_SeqRest(unsigned char param);
void UI_Seq_StopPlayback(void);
void UI_Seq_StopPlaybackFromLatch(void);

#endif
