#ifndef lcd_h
#define lcd_h

#define LCDCHAR_CENTERDOT       165
#define LCDCHAR_ARROW_RIGHT     126
#define LCDCHAR_ARROW_LEFT      127
#define LCDCHAR_HYPHEN          176
#define LCDCHAR_BRACKET_RIGHT   93
#define LCDCHAR_BRACKET_LEFT    91
#define LCDCHAR_BLANK           160
#define LCDCHAR_VERTBAR         124

#define LCD_PARAMSEPARATOR LCDCHAR_CENTERDOT

#define LCD_PAGEARROWPOSITION           19
#define LCD_BANKPATCHPOSITION           0 // top row first column
#define LCD_POTVALPOSITION              64 // 0x40 second row, first column
#define LCD_SECONDROWSTARTPOSITION      64
#define LCD_POTVALDESCRIPTIONPOSITION   4 // second row, 5th column
#define LCD_COLUMNS                     20u
#define LCD_BARGRAPHPOSITION            4
#define LCD_BARGRAPH_SEGMENT_COUNT_LIVE 16u
#define LCD_BARGRAPH_SEGMENT_COUNT_FULL LCD_COLUMNS
#define LCD_POTDESCRIPTIONPOSITION      4 // top row 4th column


// extern unsigned char RefreshSoftPanel;
extern char bufferProgmem[17];

extern void LCD_Init(void);
extern void LCD_DisplayEditBufferOrig(unsigned char value, unsigned char valtype);

extern void LCD_DisplayParamDescription( char *str); // live panel descr
extern void LCD_DisplayParamValue(unsigned char value, unsigned char valtype); // live panel value
extern void LCD_DisplayParamValueDescription( char *str); // live panel value descr

extern void LCD_DisplayPatchSelect(void);
extern void LCD_PrintRow(unsigned char row, const __FlashStringHelper *text);
/* Row text plus spaces through column 19 (clears leftover chars from longer prior text). */
extern void LCD_PrintTempRow(unsigned char row, const __FlashStringHelper *text);
extern void LCD_PadRow(unsigned char row, unsigned char column);
extern void LCD_PrintRowBankPatch(unsigned char row, unsigned char bank, unsigned char patch,
                                  const __FlashStringHelper *labelPrefix);
extern void LCD_DisplayBarGraph(unsigned char bartype, unsigned char value,
                                unsigned char startColumn = LCD_BARGRAPHPOSITION,
                                unsigned char segmentCount = LCD_BARGRAPH_SEGMENT_COUNT_LIVE);

extern void LCD_DisplayEditModePrompt(void);
extern void LCD_Display7BitSigned(unsigned char value);
/* Three columns: "  0", " +1", "+31", " -1", "-31" (MST fine tune / transpose). */
extern void LCD_DisplayMstSigned3(int signedValue);
/* Two columns: " 0", "+3", "-5". Caller must ensure |signedValue| <= 9 to stay in 2 columns. */
extern void LCD_PrintSigned2(int signedValue);
/* Menu boolean: exactly 3 columns — "On " or "Off". */
extern void LCD_PrintOnOff(bool enabled);

#endif
