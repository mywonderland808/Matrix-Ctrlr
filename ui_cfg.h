#ifndef ui_cfg_h
#define ui_cfg_h

/*
  20×2 LCD vs physical soft keys (measured on hardware):
  KEY1 sits under character column 1, KEY2 under 6, KEY3 under 10, KEY4 under 14, KEY5 under 18
  when counting 1-based from the left edge of the text area.
  Row 0 headers and row 1 values: lcd.setCursor(LCD_SOFTKEY_COLn, row) so each column stacks under the same key.
*/
#define LCD_SOFTKEY_COL1 0
#define LCD_SOFTKEY_COL2 5
#define LCD_SOFTKEY_COL3 9
#define LCD_SOFTKEY_COL4 13
#define LCD_SOFTKEY_COL5 17

// variables

// fonctions
void UI_Display_Cfg(void);
void UI_Handle_Cfg(void);
/* Called when leaving CFG for another panel mode; persists encoder edits for the current CFG page. */
void UI_Cfg_FlushOnExitCfg(unsigned char page);
void UI_Cfg_DisarmDumpMst(void);

#endif
