//#include <cmios.h>
//
//#include "main.h"
#include "chaosmatrix.h"
#include "pots.h"
#include "din.h"
#include "lcd.h"
#include "define.h"

// https://zestedesavoir.com/tutoriels/374/gestion-de-la-memoire-sur-arduino/
// http://www.nongnu.org/avr-libc/user-manual/pgmspace.html PROGMEM + pgm_read_byte_near(& )
char bufferProgmem[17];

#if CHINESE_RED_LCD
// char 255 = solid block, char 160 = blank,  45 = hyphen = - , 4 = [ , 5 = ]
const unsigned char barmap_signed[16][16] PROGMEM = { // solid bar 8-15 // 0-7
  { 45,  45,  45,  45,  45,  45,  45,  45, 255,  45,  45,  45,  45,  45,  45,  45}, // 0
  { 45,  45,  45,  45,  45,  45,  45,  45, 255, 255,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45, 255, 255, 255,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45, 255, 255, 255, 255,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45, 255, 255, 255, 255, 255,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45, 255, 255, 255, 255, 255, 255,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45, 255, 255, 255, 255, 255, 255, 255,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45, 255, 255, 255, 255, 255, 255, 255, 255}, // 15
  {255, 255, 255, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45}, // 8
  { 45, 255, 255, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45, 255, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45, 255,  45,  45,  45,  45,  45,  45,  45,  45} // 14
};

// char 255 = solid block, char 160 = blank, char  45 = -
const unsigned char barmap_mix[16][16] PROGMEM =
{
  { 45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45, 255},
  { 45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45, 255,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45, 255,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45, 255,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45, 255,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45,  45,  45, 255,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45,  45, 255,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45,  45, 255,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45,  45, 255,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45,  45, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45,  45, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45,  45, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45,  45, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45,  45, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  { 45, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  {255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45} // DJ crossfader style
};

// char 255 = solid block, char 160 = blank
const unsigned char barmap_linear[16][16] PROGMEM =
{
  { 45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45}, // 0
  {255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  {255, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  {255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  {255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  {255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  {255, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  {255, 255, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45,  45},
  {255, 255, 255, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45,  45},
  {255, 255, 255, 255, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45,  45},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45,  45},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,  45,  45,  45,  45,  45},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,  45,  45,  45,  45},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,  45,  45,  45},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,  45,  45},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,  45} // 15
};

#else

// char 255 = solid block, char 160 = blank, 176 = hyphen = - , 4 = [ , 5 = ]

const unsigned char barmap_signed[16][16] PROGMEM = { // solid bar 8-15 // 0-7
  {176, 176, 176, 176, 176, 176, 176, 176, 255, 176, 176, 176, 176, 176, 176, 176}, // 0
  {176, 176, 176, 176, 176, 176, 176, 176, 255, 255, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 255, 255, 255, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 255, 255, 255, 255, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 255, 255, 255, 255, 255, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 255, 255, 255, 255, 255, 255, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 255, 255, 255, 255, 255, 255, 255, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 255, 255, 255, 255, 255, 255, 255, 255}, // 15
  {255, 255, 255, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176}, // 8
  {176, 255, 255, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 255, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 255, 176, 176, 176, 176, 176, 176, 176, 176} // 14
};

// char 255 = solid block, char 160 = blank, char 176 = -
const unsigned char barmap_mix[16][16] PROGMEM =
{
  {176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 255},
  {176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 255, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 255, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 255, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 255, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 255, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 176, 255, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 176, 255, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 176, 255, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 176, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 176, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 176, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 176, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 176, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {176, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176} // DJ crossfader style
};

// char 255 = solid block, char 160 = blank
const unsigned char barmap_linear[16][16] PROGMEM =
{
  {176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176}, // 0
  {255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {255, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {255, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {255, 255, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176, 176},
  {255, 255, 255, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176, 176},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176, 176},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176, 176},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 176, 176, 176, 176, 176},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 176, 176, 176, 176},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 176, 176, 176},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 176, 176},
  {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 176} // 15
};
#endif


// https://www.arduino.cc/en/Reference/LiquidCrystalCreateChar
const unsigned char customChar0[] PROGMEM = { // play
  0b10000,
  0b11000,
  0b11100,
  0b11110,
  0b11110,
  0b11100,
  0b11000,
  0b10000
};

const unsigned char customChar1[] PROGMEM = { // tiny bar 1
  0b10000,
  0b10000,
  0b10000,
  0b11111,
  0b10000,
  0b10000,
  0b10000,
  0b10000
};

const unsigned char customChar2[] PROGMEM = { // tiny bar 2
  0b11000,
  0b11000,
  0b11000,
  0b11111,
  0b11000,
  0b11000,
  0b11000,
  0b11000
};

const unsigned char customChar3[] PROGMEM = { // tiny bar 3
  0b11100,
  0b11100,
  0b11100,
  0b11111,
  0b11100,
  0b11100,
  0b11100,
  0b11100
};

const unsigned char customChar4[] PROGMEM = { // tiny bar 4
  0b11110,
  0b11110,
  0b11110,
  0b11111,
  0b11110,
  0b11110,
  0b11110,
  0b11110
};

// https://omerk.github.io/lcdchargen/ generateur de char

const unsigned char customChar5[] PROGMEM = { // quarter note
  0b00010,
  0b00011,
  0b00011,
  0b00010,
  0b00010,
  0b01110,
  0b11110,
  0b01100
};

const unsigned char customChar6[] PROGMEM = { // DOWN arrow
  0b00000,
  0b00000,
  0b00000,
  0b11111,
  0b01110,
  0b00100,
  0b00000,
  0b00000
};

const unsigned char customChar7[] PROGMEM = { // UP arrow
  0b00000,
  0b00000,
  0b00000,
  0b00100,
  0b01110,
  0b11111,
  0b00000,
  0b00000

};

//const unsigned char customChar9[] PROGMEM = { // bass clef
//  0b00000,
//  0b01000,
//  0b10101,
//  0b10100,
//  0b00101,
//  0b00100,
//  0b01000,
//  0b10000
//};

//const unsigned char customChar12[] PROGMEM = { // quarter note b/w
//  0b11101,
//  0b11100,
//  0b11101,
//  0b11101,
//  0b10001,
//  0b01101,
//  0b01101,
//  0b10011
//};

/////////////////////////////////////////////////////////////////////////////
//  Initialized LCD variables
/////////////////////////////////////////////////////////////////////////////
void LCD_Init()
{
  // https://www.arduino.cc/en/Reference/LiquidCrystalCreateChar
  // https://github.com/arduino/Arduino/wiki/1.6-Frequently-Asked-Questions
  // https://github.com/hjgode/sunrise_alarm_clock/blob/master/sunrise_alarm_clock.ino
  // https://github.com/hjgode/sunrise_alarm_clock/blob/master/SpechialChars.h
  // Custom character bitmaps must be loaded before any lcd.print() call.

  byte customChar[8];

  // init custom characters:
  for (int k = 0; k < 8; k++)
    customChar[k] = pgm_read_byte_near(customChar0 + k);
  lcd.createChar(0, customChar); // PLAY

  for (int k = 0; k < 8; k++)
    customChar[k] = pgm_read_byte_near(customChar1 + k);
  lcd.createChar(1, customChar);

  for (int k = 0; k < 8; k++)
    customChar[k] = pgm_read_byte_near(customChar2 + k);
  lcd.createChar(2, customChar);

  for (int k = 0; k < 8; k++)
    customChar[k] = pgm_read_byte_near(customChar3 + k);
  lcd.createChar(3, customChar);

  for (int k = 0; k < 8; k++)
    customChar[k] = pgm_read_byte_near(customChar4 + k);
  lcd.createChar(4, customChar);

  for (int k = 0; k < 8; k++)
    customChar[k] = pgm_read_byte_near(customChar5 + k);
  lcd.createChar(5, customChar); // QUARTER NOTE

  // add more below if needed and create the necessary const unsigned char arrays for a max of 8 customChar
  for (int k = 0; k < 8; k++)
    customChar[k] = pgm_read_byte_near(customChar6 + k);
  lcd.createChar(6, customChar); // DOWN

  for (int k = 0; k < 8; k++)
    customChar[k] = pgm_read_byte_near(customChar7 + k);
  lcd.createChar(7, customChar); // UP

#if DEBUG_bargraph
  Serial.println(F("LCD_Init() "));
  Serial.println();
#endif
}

/////////////////////////////////////////////////////////////////////////////
//  The live panel displays original value on the upper left corner
/////////////////////////////////////////////////////////////////////////////
void LCD_DisplayEditBufferOrig(unsigned char value, unsigned char valtype)
{
  LCD_CursorSet(0);

  switch (valtype)
  {
    case MIXBALANCE:
    case UNSIGNED6:
    case UNSIGNED7:
      LCD_PrintBCD3(value);
      break;

    case SIGNED6:
      display6BitSigned(value);
      break;

    case SIGNED7:
      LCD_Display7BitSigned(value);
      break;

  }

  LCD_PrintChar(LCD_PARAMSEPARATOR);
}

////////////////////////////////////////////////////////////////////////////
//  The live panel displays its current value on the lower left corner
/////////////////////////////////////////////////////////////////////////////
void LCD_DisplayParamValue(unsigned char value, unsigned char valtype)
{
  lcd.setCursor(0, 1);

  switch (valtype)
  {
    case MIXBALANCE:
    case UNSIGNED6:
    case UNSIGNED7:
      LCD_PrintBCD3(value);
      break;

    case SIGNED6:
      display6BitSigned(value);
      break;

    case SIGNED7:
      LCD_Display7BitSigned(value);
      break;
  }
  lcd.setCursor(3, 1);
  lcd.print(F(" ")); // blank space
}

/////////////////////////////////////////////////////////////////////////////
//  Display description of button values, eg. LFO1 wave 'Up Sawtooth'
/////////////////////////////////////////////////////////////////////////////
void LCD_DisplayParamValueDescription(const char *data)
{
  lcd.setCursor(4, 1);
  lcd.print(data);

#if DEBUG_LCDparamvaluedescription
  Serial.print (F("LCD_DisplayParamValueDescription() ")); Serial.println(data);
#endif
}

////////////////////////////////////////////////////////////////////////////
//  Describes the parameter that was changed on the live panel (only DIN)
/////////////////////////////////////////////////////////////////////////////
void LCD_DisplayParamDescription(const char *data)
{
  lcd.setCursor(4, 0);
  lcd.print(data);

#if DEBUG_LCDparamvaluedescription
  Serial.print (F("LCD_DisplayParamDescription() ")); Serial.println(data);
#endif
}

static unsigned char lcd_bar_segment_index(unsigned char column, unsigned char segmentCount)
{
  if (segmentCount <= 1)
    return 0;
  return (unsigned char)((unsigned int)column * 15u / (unsigned int)(segmentCount - 1));
}

static unsigned char lcd_bar_fractional_column(unsigned char solidBars, unsigned char startColumn,
                                               unsigned char segmentCount)
{
  return startColumn
         + (unsigned char)((unsigned int)solidBars * (unsigned int)(segmentCount - 1) / 15u);
}

void LCD_PrintRow(unsigned char row, const __FlashStringHelper *text)
{
  lcd.setCursor(0, row);
  lcd.print(text);
}

void LCD_PrintTempRow(unsigned char row, const __FlashStringHelper *text)
{
  unsigned char column;

  lcd.setCursor(0, row);
  column = (unsigned char)lcd.print(text);
  LCD_PadRow(row, column);
}

void LCD_PadRow(unsigned char row, unsigned char column)
{
  lcd.setCursor(column, row);
  while (column < LCD_COLUMNS)
  {
    lcd.print(' ');
    column++;
  }
}

void LCD_PrintRowBankPatch(unsigned char row, unsigned char bank, unsigned char patch,
                           const __FlashStringHelper *labelPrefix)
{
  unsigned char column;

  lcd.setCursor(0, row);
  lcd.print(labelPrefix);
  LCD_PrintBCD1(bank);
  lcd.print(F(" / P"));
  column = 13;
  if (patch < 10)
    lcd.print(patch);
  else
  {
    lcd.print(patch / 10);
    lcd.print(patch % 10);
    column += 2;
  }
  if (patch < 10)
    column++;
  LCD_PadRow(row, column);
}

/////////////////////////////////////////////////////////////////////////////
//  Displays a bargraph on the lower row
/////////////////////////////////////////////////////////////////////////////
void LCD_DisplayBarGraph(unsigned char bartype, unsigned char value, unsigned char startColumn,
                         unsigned char segmentCount)
{
  /* Bar graph pixel map is calibrated for 20-column display; do not change column layout. */
  if (UI_BootUiSettleActive())
    return;

  unsigned char solid_bars = 0;
  unsigned char tiny_bars = 0;
  unsigned char i;
  unsigned char segmentIndex;

  lcd.setCursor(startColumn + LCD_Offset, 1);

  switch (bartype) {

    case UNSIGNED6: // 0/63
      solid_bars = (value >> 2); // get max 16 bars from value of 0-63
      tiny_bars =  ((value << 1) & 7 ) >> 1; // formule Julien arduino
      for (i = 0; i < segmentCount; i++)
      {
        segmentIndex = lcd_bar_segment_index(i, segmentCount);
        lcd.write(byte(pgm_read_byte_near(&barmap_linear[solid_bars][segmentIndex])));
      }
      lcd.setCursor(lcd_bar_fractional_column(solid_bars, startColumn, segmentCount) + LCD_Offset, 1);
      if (tiny_bars == 0)
        lcd.write(45);
      else if (tiny_bars == 6)
        lcd.write(255);
      else
        lcd.write(byte(tiny_bars));
      break;

    case SIGNED7: // -63/+63
      solid_bars = value >> 3;
      for (i = 0; i < segmentCount; i++)
      {
        segmentIndex = lcd_bar_segment_index(i, segmentCount);
        lcd.write(byte(pgm_read_byte_near(&barmap_signed[solid_bars][segmentIndex])));
      }
      break;

    case UNSIGNED7: // 0/127
      solid_bars = value >> 3;
      tiny_bars =  (((value) & 7 ) + 1 ) >> 1; // Julien Arduino formula that works :)
      for (i = 0; i < segmentCount; i++)
      {
        segmentIndex = lcd_bar_segment_index(i, segmentCount);
        lcd.write(byte(pgm_read_byte_near(&barmap_linear[solid_bars][segmentIndex])));
      }
      lcd.setCursor(lcd_bar_fractional_column(solid_bars, startColumn, segmentCount) + LCD_Offset, 1);
      if (tiny_bars == 0)
        lcd.write(45);
      else if (tiny_bars == 6)
        lcd.write(255);
      else
        lcd.write(byte(tiny_bars)); // customChar = tiny_bars
      break;

    case SIGNED6: // there's only one of these, the detune -32/+31
      solid_bars = value >> 3; // cannot do better :(
      for (i = 0; i < segmentCount; i++)
      {
        segmentIndex = lcd_bar_segment_index(i, segmentCount);
        lcd.write(byte(pgm_read_byte_near(&barmap_signed[solid_bars][segmentIndex])));
      }
      break;

    case MIXBALANCE: // balance DCO1 / DCO2
      solid_bars = ((value * 2) >> 3);
      for (i = 0; i < segmentCount; i++)
      {
        segmentIndex = lcd_bar_segment_index(i, segmentCount);
        lcd.write(byte(pgm_read_byte_near(&barmap_mix[solid_bars][segmentIndex])));
      }
      break;
  }

  /* barmap_* arrays moved to PROGMEM (was ~800 B RAM); pgm_read_byte_near() used above. */

#if DEBUG_bargraph
  Serial.print(F("solid bars = ")); Serial.print(solid_bars, DEC); Serial.print(F(" tiny_bars = ")); Serial.println(tiny_bars, DEC);
#endif
}

/////////////////////////////////////////////////////////////////////////////
//  requires 3 spaces, set cursor before using
//  displays a 7bit value using - and + signs
/////////////////////////////////////////////////////////////////////////////
void LCD_Display7BitSigned(unsigned char value)
{
  if (value == 0)
  {
    lcd.print("  0");
  }
  else if ( value < 64 )
  {
    lcd.print('+');
    LCD_PrintBCD2(value & 0x3f); //
  }
  else
  {
    lcd.print('-');
    LCD_PrintBCD2( 64 - (value & 0x3f)); // 0x3f
  }
}

/////////////////////////////////////////////////////////////////////////////
//  requires 3 spaces, set cursor before using
//  displays a 6bit value using - and + signs
/////////////////////////////////////////////////////////////////////////////
void display6BitSigned(unsigned char value)
{
  if (value == 0)
  {
    lcd.print("  0");
  }
  else if ( value < 32 )
  {
    lcd.print('+');
    LCD_PrintBCD2(value & 0x1f); // 0x1f
  }
  else
  {
    lcd.print('-');
    LCD_PrintBCD2(32 - (value & 0x1f)); // 0x1f
  }
}

/////////////////////////////////////////////////////////////////////////////
//  Three columns for MST globals: "  0", " +1", "+31", " -1", "-31"
/////////////////////////////////////////////////////////////////////////////
void LCD_DisplayMstSigned3(int signedValue)
{
  if (signedValue == 0)
  {
    lcd.print(F("  0"));
    return;
  }
  if (signedValue > 0)
  {
    if (signedValue < 10)
      lcd.print(F(" +"));
    else
      lcd.print('+');
    lcd.print(signedValue, DEC);
    return;
  }
  int magnitude = -signedValue;
  if (magnitude < 10)
    lcd.print(F(" -"));
  else
    lcd.print('-');
  lcd.print(magnitude, DEC);
}

void LCD_PrintSigned2(int signedValue)
{
  if (signedValue == 0)
    lcd.print(F(" 0"));
  else if (signedValue > 0)
  {
    lcd.print('+');
    lcd.print(signedValue, DEC);
  }
  else
  {
    lcd.print('-');
    lcd.print(-signedValue, DEC);
  }
}

void LCD_PrintOnOff(bool enabled)
{
  if (enabled)
    lcd.print(F("On "));
  else
    lcd.print(F("Off"));
}
