#ifndef oner_h
#define oner_h

#define Z_ACTIVE 0
#define Z_TRANSPOSE_MIDDLE 5 // 5 octav x 12 semitons = 60

// 4 zones available
#define ZONEA 0
#define ZONEB 1
#define ZONEC 2
#define ZONED 3

// Per-zone row: Z_RCH inbound MIDI ch, Z_LOW/Z_HIGH note window, Z_TRANSPOSE octave index (mid=5), Z_TCH outbound ch (LCD: Lo,Hi,rC,tC,Tr).
#define Z_RCH 0
#define Z_LOW 1
#define Z_TRANSPOSE 2
#define Z_HIGH 3
#define Z_TCH 4

extern const unsigned char defaultZONE[4][5] ;

// var
extern unsigned char ZONE[4][5];
//extern const unsigned char defaultZONE[4][5];
extern bool zActive;
extern unsigned char ui_Zone;


// fcts
extern void ZONE_Init(void);
extern void ZONE_Save(void);
extern void ZONE_Load(void);
extern void ZONE_NormalizeAllRows(void);
/* True if any two zones share rCH and overlapping Lo..Hi (invalid for routing). */
bool ZONE_ConfigHasOverlap(void);
/* 255, or peer zone A..D that conflicts with zone on rCH + pitch range. */
unsigned char ZONE_FirstOverlappingPeer(unsigned char zone);
/* Apply trial row; false if it would overlap another zone (ZONE[][] unchanged). */
bool ZONE_TryCommitRow(unsigned char zone, const unsigned char trialRow[5]);
/* Persist ZONE[][] only when valid; false leaves RAM unchanged and skips EEPROM. */
bool ZONE_SaveIfValid(void);

extern void ZoneNoteOff(byte channel, byte pitch, byte velocity);
extern void ZoneNoteOn(byte channel, byte pitch, byte velocity);
/* Inbound note + zone transpose (±5 octaves); result clamped to 0..127 for MIDI. */
extern byte Zone_TransposedPitch(byte pitch, unsigned char zone);



#endif
