#include <EEPROM.h>
#include "oner.h"


///////////////////////////////////////////////////////////
// ZONE : Split a single channel into 4 channels with Limits LM_Z
// (could be assigned to ui_variables)
///////////////////////////////////////////////////////////
const unsigned char defaultZONE[4][5] PROGMEM =
{ //rCH, Lo, transpose, Hi, tCH
  {1, 0, 5, 127, 1}, // zone A
  {2, 0, 5, 127, 2}, // zone B
  {3, 0, 5, 127, 3}, // zone C
  {4, 0, 5, 127, 4} // zone D
};

// zone arrays
unsigned char ZONE[4][5];

bool zActive;
unsigned char ui_Zone;

byte Zone_TransposedPitch(byte pitch, unsigned char zone)
{
  const int semitoneOffset =
      ((int)ZONE[zone][Z_TRANSPOSE] - (int)Z_TRANSPOSE_MIDDLE) * 12;
  int sum = (int)pitch + semitoneOffset;
  if (sum < 0)
    sum = 0;
  else if (sum > 127)
    sum = 127;
  return (byte)sum;
}

///////////////////////////////////////////////////////////
// initialise zone parameters with default value (PROGMEM of an array)
///////////////////////////////////////////////////////////
void ZONE_Init(void)
{
#if DEBUG_router
  Serial.println(F("ZONE_Init()"));
#endif

  for (unsigned char i = 0; i < 4; i++) {
    for (unsigned char j = 0; j < 5; j++) {
      ZONE[i][j] = pgm_read_byte_near(&defaultZONE[i][j]);
    }
  }

  zActive = false;

  //ZONE_Save();
}

///////////////////////////////////////////////////////////
// load zone parameters
///////////////////////////////////////////////////////////
void ZONE_Load(void)
{
#if DEBUG_router
  Serial.println(F("ZONE_Load()"));
#endif

  // read EEPROM values of ZONE[][]:
  for (unsigned char i = 0; i < 4; i++)
  {
    for (unsigned char j = 0; j < 5; j++)
    {
      ZONE[i][j] = EEPROM.read(EEPROM_ZONE + 5 * i + j); // addr + 4x5
    }
  }

  // if ZONE[][] is outbound limits, get default value :
  for (unsigned char i = 0; i < 4; i++)
  {
    if (ZONE[i][0] < 1 || ZONE[i][0] > 16) { // midi channel 1- 16
      ZONE[i][0] = pgm_read_byte_near(&defaultZONE[i][0]);
    }
    if (ZONE[i][1] < 0 || ZONE[i][1] > 127) { // lo limit 0
      ZONE[i][1] = pgm_read_byte_near(&defaultZONE[i][1]);
    }
    if (ZONE[i][2] < 0 || ZONE[i][2] > 5) { // transpose +/-5
      ZONE[i][2] = pgm_read_byte_near(&defaultZONE[i][2]);
    }
    if (ZONE[i][3] < 0 || ZONE[i][3] > 127) { // transpose +/-5
      ZONE[i][3] = pgm_read_byte_near(&defaultZONE[i][3]);
    }
    if (ZONE[i][4] < 1 || ZONE[i][4] > 16) { // midi channel 1- 16
      ZONE[i][4] = pgm_read_byte_near(&defaultZONE[i][4]);
    }
  }

  zActive = EEPROM.read(EEPROM_Z_ACTIVE);

  ZONE_NormalizeAllRows();
  if (ZONE_ConfigHasOverlap())
  {
    /* Legacy EEPROM: factory zone table (disjoint rCH + full keyboard spans). */
    for (unsigned char i = 0; i < 4; i++) {
      for (unsigned char j = 0; j < 5; j++) {
        ZONE[i][j] = pgm_read_byte_near(&defaultZONE[i][j]);
      }
    }
    zActive = false;
    ZONE_SaveIfValid();
  }
}

static void ZONE_NormalizePitchRange(unsigned char *low, unsigned char *high)
{
  if (*low > *high)
  {
    const unsigned char swap = *low;
    *low = *high;
    *high = swap;
  }
}

void ZONE_NormalizeAllRows(void)
{
  for (unsigned char zone = 0; zone < 4; ++zone)
    ZONE_NormalizePitchRange(&ZONE[zone][Z_LOW], &ZONE[zone][Z_HIGH]);
}

static bool ZONE_PitchRangesOverlap(unsigned char lowA, unsigned char highA,
                                    unsigned char lowB, unsigned char highB)
{
  ZONE_NormalizePitchRange(&lowA, &highA);
  ZONE_NormalizePitchRange(&lowB, &highB);
  return !(highA < lowB || highB < lowA);
}

static bool ZONE_RowsConflict(unsigned char zoneA, const unsigned char rowA[5],
                              unsigned char zoneB, const unsigned char rowB[5])
{
  (void)zoneA;
  (void)zoneB;
  if (rowA[Z_RCH] != rowB[Z_RCH])
    return false;
  return ZONE_PitchRangesOverlap(rowA[Z_LOW], rowA[Z_HIGH], rowB[Z_LOW], rowB[Z_HIGH]);
}

bool ZONE_ConfigHasOverlap(void)
{
  ZONE_NormalizeAllRows();
  for (unsigned char zoneA = 0; zoneA < 4; ++zoneA)
  {
    for (unsigned char zoneB = zoneA + 1; zoneB < 4; ++zoneB)
    {
      if (ZONE_RowsConflict(zoneA, ZONE[zoneA], zoneB, ZONE[zoneB]))
        return true;
    }
  }
  return false;
}

unsigned char ZONE_FirstOverlappingPeer(unsigned char zone)
{
  if (zone > ZONED)
    return 255;

  ZONE_NormalizeAllRows();
  for (unsigned char peer = 0; peer < 4; ++peer)
  {
    if (peer == zone)
      continue;
    if (ZONE_RowsConflict(zone, ZONE[zone], peer, ZONE[peer]))
      return peer;
  }
  return 255;
}

static void ZONE_ClampRowFields(unsigned char row[5])
{
  if (row[Z_RCH] < 1 || row[Z_RCH] > 16)
    row[Z_RCH] = 1;
  if (row[Z_TCH] < 1 || row[Z_TCH] > 16)
    row[Z_TCH] = 1;
  if (row[Z_LOW] > 127)
    row[Z_LOW] = 127;
  if (row[Z_HIGH] > 127)
    row[Z_HIGH] = 127;
  if (row[Z_TRANSPOSE] > 10)
    row[Z_TRANSPOSE] = 10;
  ZONE_NormalizePitchRange(&row[Z_LOW], &row[Z_HIGH]);
}

bool ZONE_TryCommitRow(unsigned char zone, const unsigned char trialRow[5])
{
  unsigned char row[5];

  if (zone > ZONED)
    return false;

  for (unsigned char field = 0; field < 5; ++field)
    row[field] = trialRow[field];

  ZONE_ClampRowFields(row);

  for (unsigned char peer = 0; peer < 4; ++peer)
  {
    if (peer == zone)
      continue;
    if (ZONE_RowsConflict(zone, row, peer, ZONE[peer]))
      return false;
  }

  for (unsigned char field = 0; field < 5; ++field)
    ZONE[zone][field] = row[field];

  return true;
}

bool ZONE_SaveIfValid(void)
{
  ZONE_NormalizeAllRows();
  if (ZONE_ConfigHasOverlap())
    return false;

#if DEBUG_router
  Serial.println(F("ZONE_Save()"));
#endif

  for (unsigned char i = 0; i < 4; i++) {
    for (unsigned char j = 0; j < 5; j++) {
      EEPROM.update(EEPROM_ZONE + 5 * i + j, ZONE[i][j]);
    }
  }

  EEPROM.update(EEPROM_Z_ACTIVE, zActive);
  return true;
}

///////////////////////////////////////////////////////////
// save zone parameters into arduino EEPROM
///////////////////////////////////////////////////////////
void ZONE_Save(void)
{
  (void)ZONE_SaveIfValid();
}

///////////////////////////////////////////////////////////
// assign and route a noteOff to a zone
///////////////////////////////////////////////////////////
void ZoneNoteOff(byte channel, byte pitch, byte velocity)
{
#if DEBUG_router
  Serial.println(F("ZoneNoteOff()"));
#endif

  MIDI_Incoming = true; // show that we receive midi message

  if (zActive == true)
  {
    for (unsigned char z = ZONEA; z <= ZONED; ++z) {
      if ((channel == ZONE[z][Z_RCH]) && (pitch >= ZONE[z][Z_LOW]) && (pitch <= ZONE[z][Z_HIGH]) )
      {
        const byte transposedPitch = Zone_TransposedPitch(pitch, z);
        HandleNoteOff(ZONE[z][Z_TCH], transposedPitch, velocity);
        return;
      }
    }
  }
  else
    HandleNoteOff(channel, pitch, velocity);
}

///////////////////////////////////////////////////////////
// assign and route a noteOff to a zone
///////////////////////////////////////////////////////////
void ZoneNoteOn(byte channel, byte pitch, byte velocity)
{
#if DEBUG_router
  Serial.println(F("ZoneNoteOn()"));
#endif

  MIDI_Incoming = true; // show that we receive midi message

  if (zActive == true) {
    for (unsigned char z = ZONEA; z <= ZONED; ++z)
    {
      if ((channel == ZONE[z][Z_RCH]) && (pitch >= ZONE[z][Z_LOW]) && (pitch <= ZONE[z][Z_HIGH]) )
      {
        const byte transposedPitch = Zone_TransposedPitch(pitch, z);
        HandleNoteOn(ZONE[z][Z_TCH], transposedPitch, velocity);
        return;
      }
    }
  }
  else
    HandleNoteOn(channel, pitch, velocity);

}

///////////////////////////////////////////////////////////
// assign and route a Control message to a zone
///////////////////////////////////////////////////////////
void ZoneControlChange(byte CCchannel, byte CCnumber, byte CCvalue)
{
#if DEBUG_router
  Serial.println(F("ZoneControlChange()"));
#endif

  MIDI_Incoming = true; // show that we receive midi message

  if (zActive == true) {
    for (unsigned char z = ZONEA; z <= ZONED; ++z)
    {
      if ((CCchannel == ZONE[z][Z_RCH])) { // rCH ZONEA
        HandleControlChange(ZONE[z][Z_TCH], CCnumber, CCvalue);
      }
    }
  }
  else
    HandleControlChange(CCchannel, CCnumber, CCvalue);

}

///////////////////////////////////////////////////////////
// assign and route an aftertouch message to a zone 
///////////////////////////////////////////////////////////
void ZoneAfterTouchChannel(byte channel, byte pressure)
{
#if DEBUG_router
  Serial.println(F("ZoneControlChange()"));
#endif

  MIDI_Incoming = true; // show that we receive midi message

  if (zActive == true) {
    for (unsigned char z = ZONEA; z <= ZONED; ++z)
    {
      if ((channel == ZONE[z][Z_RCH])) { // rCH ZONEA
        HandleAfterTouchChannel(ZONE[z][Z_TCH], pressure);
      }
    }
  }
  else
    HandleAfterTouchChannel(channel, pressure);

}

///////////////////////////////////////////////////////////
// assign and route a pitchbend message to a zone 
///////////////////////////////////////////////////////////
void ZonePitchBend(byte channel, int bend)
{
#if DEBUG_router
  Serial.println(F("ZoneControlChange()"));
#endif

  MIDI_Incoming = true; // show that we receive midi message

  if (zActive == true) {
    for (unsigned char z = ZONEA; z <= ZONED; ++z)
    {
      if ((channel == ZONE[z][Z_RCH])) { // rCH ZONEA
        HandlePitchBend(ZONE[z][Z_TCH], bend);
      }
    }
  }
  else
    HandlePitchBend(channel, bend);

}

///////////////////////////////////////////////////////////
// assign and route a aftertouch message to a zone 
///////////////////////////////////////////////////////////
void ZoneProgramChange(byte channel, byte program)
{
#if DEBUG_router
  Serial.println(F("ZoneProgramChange()"));
#endif

  MIDI_Incoming = true; // show that we receive midi message

  if (zActive == true) {
    for (unsigned char z = ZONEA; z <= ZONED; ++z)
    {
      if ((channel == ZONE[z][Z_RCH])) { // rCH ZONEA
        HandleProgramChange(ZONE[z][Z_TCH], program);
      }
    }
  }
  else
    HandleProgramChange(channel, program);

}
