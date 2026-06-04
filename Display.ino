#include "Display.h"
#include "define.h"
#include "pots.h"
#include "softpanel.h"
#include "livepanel.h"
#include "ui_arp.h"
#include "ui_patch.h"
#include "hostlink.h"
#include "matrix_masters.h"
#include <elapsedMillis.h>

app_flags_t app_flags;

static elapsedMillis livePanelBlinkElapsed;

#define LIVEPANEL_BLINK_INTERVAL_MS 20u /* ~50 Hz, was Timer3 period */

///////////////////////////////////////////////////////////
// firmware startup display
///////////////////////////////////////////////////////////
void Display_FW(void) {
  lcd.setCursor(0, 0); lcd.print(F("ALPES MACHINES 2017 "));
  lcd.setCursor(0, 1); lcd.print(F("Matrix Ctrlr ")); lcd.print(firmware);
  delay(255); // to read it ^^
  //LCD_Clear(); // flush lcd
}

/////////////////////////////////////////////////////////////////////////////
//  This function is called in the mainloop when no temporary message is shown
//  on screen. Print the realtime messages here
//
// the live panel should only display on the lcd when we're in patch mode.
/////////////////////////////////////////////////////////////////////////////
void Display_Tick(void) {

  if (hostlink_import_active || HostLink_ResultMessageActive())
  {
    LED_Commit();
    return;
  }

  // display encoder movements
  if (app_flags.Display_ENC_Req)
  {
    SoftPanel_DisplayHandler();
    app_flags.Display_ENC_Req = 0; // handled
  }

  // display analog pot movements
  if (app_flags.Display_Pot_Req == 1 && (SoftPanel.Mode == Patch))
  {
    //		LivePanel_DisplayAin();
    app_flags.Display_Pot_Req = 0; // handled
  }

  // display buttons
  if (app_flags.Display_DIN_Req)
  {
    // DO NOT ENABLE THIS SECTION OR DCO2 ClIC is shown at startup:
    //    if (DIN_ConfigMap[last_din_pin].group == BUTGRP_LIVE && SoftPanel.Mode == Patch )
    //     LivePanel_DisplayDin(last_din_pin);
    //  else
    SoftPanel_DisplayHandler();
    app_flags.Display_DIN_Req = 0; // handled
  }

  // display notes pitch while playing sequence
  if (app_flags.Display_ARP_Req && (elapsedTime > interval))
  {
    UI_Display_Arp(); // SoftPanel_DisplayHandler();
    app_flags.Display_ARP_Req = 0;
  }

  UI_Softpanel_PollTimedDisplays();

  if (livePanelBlinkElapsed >= LIVEPANEL_BLINK_INTERVAL_MS)
  {
    livePanelBlinkElapsed = 0;
    LivePanel_BlinkLEDs();
    LivePanel_BlinkLFOs();
  }

  // Commit LED layers once per display tick to avoid multi-writer races.
  LED_Commit();

}

/////////////////////////////////////////////////////////////////////////////
// not implemented
/////////////////////////////////////////////////////////////////////////////
void LCD_Display(void)
{

}

void UI_Softpanel_PollTimedDisplays(void)
{
  static bool uiTempMessageWasActive;

  UI_Arp_PollBpmDisplay();
  UI_Patch_PollScrollPreview();

  /* MST GET/SND status uses row 1; redraw MST values after the overlay expires. */
  bool uiTempMessageActive = UI_TempMessageActive();
  if (uiTempMessageWasActive && !uiTempMessageActive
      && SoftPanel.Mode == Cfg && MatrixMasters_IsCfgMstPage(SoftPanel.Page))
    app_flags.Display_DIN_Req = 1;
  uiTempMessageWasActive = uiTempMessageActive;
}
