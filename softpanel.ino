#include "pots.h"
#include "lcd.h"
#include "din.h"
#include "chaosmatrix.h"
#include "Midi.h"
#include "softpanel.h"
#include "memo.h"
#include "EEPROM.h"
#include "ui_softkey_semantics.h"
#include "ui_cfg.h"
#include "hostlink.h"

extern bool RefreshSoftPanel;

SoftPanel_t SoftPanel;
enum PanelMode_t getpanelmode();
static unsigned char arp_shift_prev_page(void);

void handle_patch(void);
void handle_edit(void);
void handle_arp(void);
void handle_cfg(void);
void display_patch(void);
void display_edit(void);
void display_oscillators(void);
void display_filter(void);
void display_envelopes(void);
void display_keyboard(void);
void display_matrix(void);
void display_arp(void);
void display_cfg(void);
void set_panelmode_led(void);
void scan_edit_buttons(void);
static unsigned char mode_has_subpages(enum PanelMode_t mode);
static void clear_softkey_overlay_leds(void);
static unsigned char edit_button_matches_key_pin(unsigned char din_pin, enum EditButton_t eb);
static unsigned char din_pin_for_edit_button(enum EditButton_t eb);
/////////////////////////////////////////////////////////////////////////////
//  Initializes variables for the softpanel
/////////////////////////////////////////////////////////////////////////////
void SoftPanel_Init()
{
  ProgramNumber = 0;
  BankNumber = 0;
  ProgramNumberEdit = ProgramNumber;
  BankNumberEdit = BankNumber;

  // soft panel setup
  SoftPanel.Mode          = Patch;
  SoftPanel.Selected_Ramp = RAMP1;
  SoftPanel.Selected_Osc  = DCO1; // 0 = DCO1, 1 = DCO2
  SoftPanel.Selected_Env	= ENV1; // 0 = ENV1, 1 = ENV2, 2 = ENV3
  SoftPanel.Selected_LFO	= LFO1; // 0 = LFO1, 1 = LFO2

  // light up the led for panel mode
  DOUT_PinSet(DOUT_PATCH_SELECT, 1);

  SoftPanel.SoftKeyFxAck           = 0;
  SoftPanel.SubmenuNavKeyBlink     = 0;
  SoftPanel.SuppressOneSoftButton = 255;

  FilterSustainMode       = EEPROM.read(EEPROM_FILTERSUSTAIN_MODE);
  FilterCutoffMode        = FILTER_FREQ_MODE_SYSEX;

  SoftPanel_DisplayHandler();
}

static unsigned char edit_button_matches_key_pin(unsigned char din_pin, enum EditButton_t eb)
{
  if (eb < Edit1 || eb > Edit5)
    return 0;
  if (din_pin == DIN_OSCILLATORS && eb == Edit1)
    return 1;
  if (din_pin == DIN_FILTER && eb == Edit2)
    return 1;
  if (din_pin == DIN_ENVELOPES && eb == Edit3)
    return 1;
  if (din_pin == DIN_KEYBOARD && eb == Edit4)
    return 1;
  if (din_pin == DIN_MATRIX && eb == Edit5)
    return 1;
  return 0;
}

static unsigned char din_pin_for_edit_button(enum EditButton_t eb)
{
  switch (eb)
  {
    case Edit1: return DIN_OSCILLATORS;
    case Edit2: return DIN_FILTER;
    case Edit3: return DIN_ENVELOPES;
    case Edit4: return DIN_KEYBOARD;
    case Edit5: return DIN_MATRIX;
    default: return 255;
  }
}

static void apply_softkey_arm_leds(void)
{
  unsigned char k1 = 0, k2 = 0, k3 = 0, k4 = 0, k5 = 0;

  if (SoftPanel.EditButton >= Edit1 && SoftPanel.EditButton <= Edit5)
  {
    unsigned char p = din_pin_for_edit_button(SoftPanel.EditButton);
    if (p != 255 && SoftPanel_EncoderArmPinAllowed(p))
    {
      switch (SoftPanel.EditButton)
      {
        case Edit1: k1 = 1; break;
        case Edit2: k2 = 1; break;
        case Edit3: k3 = 1; break;
        case Edit4: k4 = 1; break;
        case Edit5: k5 = 1; break;
        default: break;
      }
    }
  }
  LED_SetWriteLayer(LED_LAYER_SELECTION);
  DOUT_PinSet_Keypanel(k1, k2, k3, k4, k5, 0);
}

void SoftPanel_DisplayHandler()
{
  if (hostlink_import_active || HostLink_ResultMessageActive())
    return;

  const unsigned char transitioned_mode_or_page =
      (unsigned char)(SoftPanel.Mode != SoftPanel.LastMode || SoftPanel.LastPage != SoftPanel.Page);

  /* Menu change must paint immediately; stale row-1 temp text from the previous mode blocks PATCH keys. */
  if (transitioned_mode_or_page)
    elapsedTime = ELAPSED_TEMP_MESSAGE_EXPIRED_MS;

  if (SoftPanel.Mode != SoftPanel.LastMode || SoftPanel.LastPage != SoftPanel.Page)
  {
    SoftPanel.IsNewPage = 1;
    RefreshSoftPanel    = 0;
  }
  else if (RefreshSoftPanel)
  {
    RefreshSoftPanel = 0;
  }
  if (SoftPanel.IsNewPage)
    clear_softkey_overlay_leds();
  /* Hub KEY1..5 change SoftPanel.Page; scan_edit_buttons() latches Edit* on the same pin.
     Clear arm on page change — user re-taps a column key on the destination page to arm encoder/+/-.
     Same-page soft-key press keeps arm (CH on GLB page 2, VIB Spd on MST page 12, etc.). */
  if (transitioned_mode_or_page)
  {
    if (SoftPanel.Mode != Cfg)
      SoftPanel.EditButton = Edit0;
    else if (SoftPanel.LastPage != SoftPanel.Page)
      SoftPanel.EditButton = Edit0;
    else
    {
      unsigned char nav_pin = SoftPanel.Button;
      if (!DIN_IsSoftKeyRowPin(nav_pin) || !SoftPanel_EncoderArmPinAllowed(nav_pin))
        SoftPanel.EditButton = Edit0;
    }
  }
  /* Edit patch-name page uses lcd.blink(); turn off elsewhere to avoid a blinking block cursor. */
  if (!(SoftPanel.Mode == Edit && SoftPanel.Page == SOFT_PAGE2))
    lcd.noBlink();
  LED_ClearLayer(LED_LAYER_SELECTION);
  LED_SetWriteLayer(LED_LAYER_SELECTION);
  set_panelmode_led();
  LED_SetWriteLayer(LED_LAYER_TOGGLE);

  switch (SoftPanel.Mode)
  {
    case Patch:
      UI_Display_Patch();
      break;

    case Edit:
      UI_Display_Edit();
      break;

    case Oscillators:
      UI_Display_Oscillators();
      break;

    case Filter:
      UI_Display_Filter();
      break;

    case Envelopes:
      UI_Display_Envelopes();
      break;

    case Keyboard:
      UI_Display_Keyboard();
      break;

    case Matrix:
      UI_Display_Matrix();
      break;

    case Arp:
      UI_Display_Arp();
      break;

    case Cfg:
      UI_Display_Cfg();
      break;

    default:
      break;
  }

  apply_softkey_arm_leds();

  // PAGE LED: ON if (!Shift && plain PAGE advances) OR (Shift && SHIFT+PAGE can go back one page).
  // Holding Shift on the first page of a menu/submenu turns the LED off (no backward move).
  LED_SetWriteLayer(LED_LAYER_TOGGLE);
  DOUT_PinSet(DIN_ConfigMap[DIN_PAGE].dout_pin, mode_has_subpages(SoftPanel.Mode));

  SoftPanel.LastMode = SoftPanel.Mode;
  SoftPanel.LastPage = SoftPanel.Page;
  SoftPanel.IsNewPage = 0;
  LED_Commit();
}

/////////////////////////////////////////////////////////////////////////////
//  Sends MIDI and updates EditBuffer[device]
/////////////////////////////////////////////////////////////////////////////
void SoftPanel_AckSoftKeyActivity(void)
{
  if (DIN_IsSoftKeyRowPin(SoftPanel.Button))
    SoftPanel.SoftKeyFxAck = 1;
}

void SoftPanel_ClearKeyArmOverlays(void)
{
  SoftPanel.EditButton = Edit0;
  LED_InitLayersIfNeeded();
  LED_SetWriteLayer(LED_LAYER_SELECTION);
  DOUT_PinSet0(DOUT_DCO);
  DOUT_PinSet0(DOUT_FILTER);
  DOUT_PinSet0(DOUT_ENV);
  DOUT_PinSet0(DOUT_KBD);
  DOUT_PinSet0(DOUT_MATRIXMOD);
  LED_SetWriteLayer(LED_LAYER_ACTIVITY);
  DOUT_PinSet0(DOUT_DCO);
  DOUT_PinSet0(DOUT_FILTER);
  DOUT_PinSet0(DOUT_ENV);
  DOUT_PinSet0(DOUT_KBD);
  DOUT_PinSet0(DOUT_MATRIXMOD);
  LED_Commit();
  RefreshSoftPanel = true;
}

void SoftPanel_Handler(unsigned char pin, signed char encval)
{
  SoftPanel.Button = pin;
  SoftPanel.EncoderValue = encval;
  SoftPanel.SoftKeyFxAck = 0;

  /* SOFT_EDIT_1..5 share DIN values with submenu keys; capture hub before getpanelmode(). */
  unsigned char was_edit_hub = (unsigned char)(SoftPanel.Mode == Edit && SoftPanel.Page == SOFT_PAGE1);
  enum PanelMode_t mode_before_panel = SoftPanel.Mode;
  unsigned char page_before_panel = SoftPanel.Page;

  if (SoftPanel.Mode == Cfg && SoftPanel.Button == DIN_CFG)
    UI_Cfg_FlushOnExitCfg(SoftPanel.Page);

  SoftPanel.Mode = getpanelmode();

  if (mode_before_panel == Cfg && SoftPanel.Mode != Cfg)
    UI_Cfg_FlushOnExitCfg(page_before_panel);

  if (SoftPanel.SuppressOneSoftButton != 255 && SoftPanel.Button == SoftPanel.SuppressOneSoftButton)
    SoftPanel.Button = 255;
  SoftPanel.SuppressOneSoftButton = 255;

  /* Global page-back: SHIFT+PAGE steps back within the current mode until page 1, then stops
     (no wrap to last page). Cfg uses local SHIFT+PAGE handlers instead. */
  if (SoftPanel.Button == DIN_PAGE && Shift && SoftPanel.Mode != Cfg)
  {
    /* ARP nav is non-sequential (hub 6 -> 1 Perform -> 3 Shared Setup -> 2 SEQ -> 5 CHORD), so
       back-step follows an explicit chain, not a plain page decrement. Perform/hub are terminal
       (no wrap); the ARP button returns to the hub. Other modes are sequential: --page to page 1. */
    if (SoftPanel.Mode == Arp)
      SoftPanel.Page = arp_shift_prev_page();
    else if (SoftPanel.Page > SOFT_PAGE1)
      --SoftPanel.Page;

    SoftPanel.Button = 255; // consume button to avoid normal DIN_PAGE forward handling
  }

#if(DEBUG_softpanel)
  Serial.print(F("SoftPanel_Handler()/ pin ")); Serial.print(SoftPanel.Button, DEC); 
  Serial.print(F(" /encval : "));Serial.print(SoftPanel.EncoderValue, DEC); 
  Serial.print(F("/ SoftPanel.Mode : ")); Serial.println(SoftPanel.Mode, DEC);
#endif

  scan_edit_buttons();

  /* getpanelmode() clears EditButton on menu_select, but scan_edit_buttons() maps the same
     pin (e.g. SOFT_EDIT_1 == DIN_OSCILLATORS) back to Edit1..5 — that latched the nav key LED. */
  if (was_edit_hub && (SoftPanel.Mode == Oscillators || SoftPanel.Mode == Filter || SoftPanel.Mode == Envelopes || SoftPanel.Mode == Keyboard || SoftPanel.Mode == Matrix))
    SoftPanel.EditButton = Edit0;

  switch (SoftPanel.Mode)
  {
    case Patch:
      //    Device_Select(pin);
      UI_Handle_Patch();
      break;

    case Edit:
      UI_Handle_Edit();
      break;

    case Envelopes:
      UI_Handle_Envelopes();
      break;

    case Keyboard:
      UI_Handle_Keyboard();
      break;

    case Oscillators:
      UI_Handle_Oscillators();
      break;

    case Filter:
      UI_Handle_Filter();
      break;

    case Matrix:
      UI_Handle_Matrix();
      break;

    case Arp:
      UI_Handle_Arp();
      break;

    case Cfg:
      UI_Handle_Cfg();
      break;

    default:
      break;
  }

  {
    unsigned char ack_from_handlers = SoftPanel.SoftKeyFxAck;
    unsigned char key_pin = SoftPanel.Button;

    if (!ack_from_handlers && key_pin != 255 && SoftPanel_EncoderArmPinAllowed(key_pin)
        && SoftPanel.EditButton >= Edit1 && SoftPanel.EditButton <= Edit5
        && edit_button_matches_key_pin(key_pin, SoftPanel.EditButton))
      SoftPanel_AckSoftKeyActivity();

    /* Keep Edit1..5 after encoder-column arms in CFG; clearing here broke CH/P1/../VIB arm → encoder/+/- . */
    if (ack_from_handlers && key_pin != 255 && DIN_IsSoftKeyRowPin(key_pin)
        && !(SoftPanel.Mode == Cfg && SoftPanel_EncoderArmPinAllowed(key_pin)))
      SoftPanel.EditButton = Edit0;
  }

  if (SoftPanel.SubmenuNavKeyBlink)
  {
    SoftPanel.SoftKeyFxAck = 1;
    SoftPanel.SubmenuNavKeyBlink = 0;
  }
}

static void clear_softkey_overlay_leds(void)
{
  unsigned char previous_layer = LED_GetWriteLayer();

  LED_SetWriteLayer(LED_LAYER_TOGGLE);
  DOUT_PinSet0(DOUT_DCO);
  DOUT_PinSet0(DOUT_FILTER);
  DOUT_PinSet0(DOUT_ENV);
  DOUT_PinSet0(DOUT_KBD);
  DOUT_PinSet0(DOUT_MATRIXMOD);

  LED_SetWriteLayer(LED_LAYER_ACTIVITY);
  DOUT_PinSet0(DOUT_DCO);
  DOUT_PinSet0(DOUT_FILTER);
  DOUT_PinSet0(DOUT_ENV);
  DOUT_PinSet0(DOUT_KBD);
  DOUT_PinSet0(DOUT_MATRIXMOD);

  LED_SetWriteLayer(previous_layer);
}

/////////////////////////////////////////////////////////////////////////////
//  Light up leds when the edit button is pressed.
/////////////////////////////////////////////////////////////////////////////
void set_panelmode_led()
{
  LED_SetWriteLayer(LED_LAYER_SELECTION);
  DOUT_PinSet0(DIN_ConfigMap[DIN_PATCH].dout_pin);
  DOUT_PinSet0(DIN_ConfigMap[DIN_EDIT].dout_pin);
  DOUT_PinSet0(DIN_ConfigMap[DIN_ARP].dout_pin);
  DOUT_PinSet0(DIN_ConfigMap[DIN_CFG].dout_pin);
  /* Edit submenus share the same soft keys as DCO/FLT/ENV/...; keep those mode LEDs off here
     so only DIN_Notify's activity layer gives momentary press feedback. */
  DOUT_PinSet0(DIN_ConfigMap[DIN_OSCILLATORS].dout_pin);
  DOUT_PinSet0(DIN_ConfigMap[DIN_FILTER].dout_pin);
  DOUT_PinSet0(DIN_ConfigMap[DIN_ENVELOPES].dout_pin);
  DOUT_PinSet0(DIN_ConfigMap[DIN_KEYBOARD].dout_pin);
  DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX].dout_pin);

  DOUT_PinSet0(DIN_ConfigMap[DIN_PAGE].dout_pin); // enforced later by centralized PAGE policy
  switch (SoftPanel.Mode)
  {
    case Patch:
      DOUT_PinSet1(DIN_ConfigMap[DIN_PATCH].dout_pin);
      break;
    case Edit:
      DOUT_PinSet1(DIN_ConfigMap[DIN_EDIT].dout_pin);
      break;
    case Arp:
      DOUT_PinSet1(DIN_ConfigMap[DIN_ARP].dout_pin);
      break;

    case Cfg :
      DOUT_PinSet1(DIN_ConfigMap[DIN_CFG].dout_pin);
      break;

    case Oscillators:
    case Filter:
    case Envelopes:
    case Keyboard:
    case Matrix:
      /* Still in the Edit workflow: keep EDIT lit; section key LEDs stay momentary-only. */
      DOUT_PinSet1(DIN_ConfigMap[DIN_EDIT].dout_pin);
      break;

    default:
      break;
  }
}

/* Cfg: PAGE advances only while there is a forward next page (no wrap); terminal pages LED off. */
static unsigned char cfg_plain_page_advances(void)
{
  switch (SoftPanel.Page)
  {
    case SOFT_PAGE12:   /* MST vibrato speed -> amp */
    case SOFT_PAGE13:   /* MST vibrato amp -> MIDI */
    case SOFT_PAGE14:   /* MST MIDI -> pedals */
    case SOFT_PAGE15:   /* MST pedals -> misc globals */
    case SOFT_PAGE2:    /* GLB basics -> mirror/routing */
    case SOFT_PAGE3:    /* GLB mirror/routing -> zone quick */
    case SOFT_PAGE24:   /* GLB zone quick -> full zone editor */
      return 1;
    default:
      return 0;
  }
}

/* CFG: Shift+PAGE can step back only on these pages (matches UI_Handle_Cfg). */
static unsigned char cfg_shift_page_can_go_back(void)
{
  switch (SoftPanel.Page)
  {
    case SOFT_PAGE12:   /* -> CONFIGURE hub */
    case SOFT_PAGE13:   /* -> vibrato speed */
    case SOFT_PAGE14:   /* -> vibrato amp */
    case SOFT_PAGE15:   /* -> MIDI */
    case SOFT_PAGE16:   /* -> pedals */
    case SOFT_PAGE3:    /* back to GLB basics (CH/LOC/CLK/AdF/Enc) */
    case SOFT_PAGE24:   /* back to mirror/routing */
    case SOFT_PAGE22:   /* back to zone quick page */
    case SOFT_PAGE51:   /* EEPROM ops -> CONFIGURE hub */
      return 1;
    default:
      return 0;
  }
}

/* ARP SHIFT+PAGE back-step along the non-sequential chain hub(6) -> 1 Perform -> 3 Shared Setup
   -> 2 SEQ -> 5 CHORD. Perform (page 1) and the hub are terminal (no wrap); ARP button -> hub. */
static unsigned char arp_shift_prev_page(void)
{
  switch (SoftPanel.Page)
  {
    case SOFT_PAGE5: return SOFT_PAGE2; // CHORD -> SEQ
    case SOFT_PAGE2: return SOFT_PAGE3; // SEQ -> Shared Setup
    case SOFT_PAGE3: return SOFT_PAGE1; // Shared Setup -> Perform
    default:         return SoftPanel.Page; // Perform / hub: terminal
  }
}

static unsigned char shift_page_can_go_back(enum PanelMode_t mode)
{
  if (!Shift)
    return 0;
  if (mode == Cfg)
    return cfg_shift_page_can_go_back();
  if (mode == Arp)
    /* Back allowed on detail pages that have a predecessor: Shared Setup (3), SEQ (2), CHORD (5).
       Perform (page 1) and the hub (page 6) are terminal. Page 4 is retired. */
    return (unsigned char)(SoftPanel.Page > SOFT_PAGE1 && SoftPanel.Page < SOFT_PAGE6);
  return SoftPanel.Page > SOFT_PAGE1;
}

static unsigned char plain_page_advances(enum PanelMode_t mode)
{
  switch (mode)
  {
    case Cfg:
      return cfg_plain_page_advances();

    case Patch:
      /* P1–P3: PAGE forward; P4 copy/paste: terminal (plain PAGE no-op). */
      return (SoftPanel.Page <= SOFT_PAGE3) ? 1 : 0;

    case Edit:
      return (SoftPanel.Page <= SOFT_PAGE4) ? 1 : 0;

    case Arp:
      /* ARP nav: hub (6) -> 1 Perform -> 3 Shared Setup -> 2 SEQ -> 5 CHORD. PAGE advances from the
         hub and pages 1/3/2; CHORDS (page 5) is terminal (no wrap). ARP button returns to the hub. */
      return (SoftPanel.Page != SOFT_PAGE5) ? 1 : 0;

    case Oscillators:
    case Filter:
    case Envelopes:
    case Matrix:
      /* Three-page edit submenus: forward PAGE only until last page (no wrap). */
      return (SoftPanel.Page < SOFT_PAGE3) ? 1 : 0;

    case Keyboard:
      /* Two-page edit submenu: forward PAGE only from first page. */
      return (SoftPanel.Page < SOFT_PAGE2) ? 1 : 0;

    default:
      return 0;
  }
}

/* PAGE LED: plain PAGE hint only while Shift is not held; Shift+PAGE hint only when back is possible. */
static unsigned char mode_has_subpages(enum PanelMode_t mode)
{
  unsigned char forward = (unsigned char)(!Shift && plain_page_advances(mode));
  unsigned char sback   = shift_page_can_go_back(mode);
  return forward || sback;
}

void SoftPanel_RefreshPageLed(void)
{
  LED_InitLayersIfNeeded();
  LED_SetWriteLayer(LED_LAYER_TOGGLE);
  DOUT_PinSet(DIN_ConfigMap[DIN_PAGE].dout_pin, mode_has_subpages(SoftPanel.Mode));
  LED_Commit();
}

/////////////////////////////////////////////////////////////////////////////
//  These buttons keep track of which displayed paramter will be edited by the encoder
/////////////////////////////////////////////////////////////////////////////
void scan_edit_buttons()
{
  enum EditButton_t requested = Edit0;
  unsigned char is_edit_key = 0;

  switch (SoftPanel.Button)
  {
    case SOFT_EDIT_1:
      requested = Edit1;
      is_edit_key = 1;
      break;

    case SOFT_EDIT_2:
      requested = Edit2;
      is_edit_key = 1;
      break;

    case SOFT_EDIT_3:
      requested = Edit3;
      is_edit_key = 1;
      break;

    case SOFT_EDIT_4:
      requested = Edit4;
      is_edit_key = 1;
      break;

    case SOFT_EDIT_5:
      requested = Edit5;
      is_edit_key = 1;
      break;

    case SOFT_EDIT_SHIFT:
      SoftPanel.EditButton = EditShift;
      break;

    case SOFT_EDIT_ALT :
      SoftPanel.EditButton = EditAlt;
      break;

    case SOFT_EDIT_ENC_CLIC:
      // Encoder push is handled via SoftPanel.Button in each mode; do not overwrite
      // the selected soft key (Edit1..5) used for encoder routing and ARP focus LEDs.
      break;

    default:
      break;
  }

  if (is_edit_key)
  {
    /* Re-press to disarm: tapping the already-armed column key again clears the arm, so the
       encoder and +/- fall back to idle/no-op on that page (frees them for context actions like
       the SEQ play-step nudge). Only applies to keys that actually arm on this page; toggle/action
       keys are not arm-able, so they keep their normal handler path (which acks and clears anyway). */
    if (requested == SoftPanel.EditButton
        && SoftPanel_EncoderArmPinAllowed(din_pin_for_edit_button(requested)))
      SoftPanel.EditButton = Edit0;
    else
      SoftPanel.EditButton = requested;
  }
  
#if(DEBUG_softpanel)
  Serial.print(F("scan_edit_buttons()/ SoftPanel.EditButton : ")); Serial.println(SoftPanel.EditButton, DEC);
#endif
}

/////////////////////////////////////////////////////////////////////////////
// Determine what mode were in and return it
/////////////////////////////////////////////////////////////////////////////
enum PanelMode_t getpanelmode()
{
  enum PanelMode_t mode = SoftPanel.Mode; // default
  unsigned char menu_select = 0;
  unsigned char allow_submenu_shortcuts = 0;

  // Submenu shortcuts must only be active from Edit root context.
  // In all other modes, these shared keys are local SOFT_EDIT controls.
  if (SoftPanel.Mode == Edit && SoftPanel.Page == SOFT_PAGE1)
    allow_submenu_shortcuts = 1;

  switch (SoftPanel.Button)
  {
    case DIN_PATCH:  // set panel mode to patch
      mode = Patch;
      menu_select = 1;
      break;

    case DIN_EDIT:  // set panel mode to edit
      mode = Edit;
      menu_select = 1;
      break;

    case DIN_ARP: // // set panel mode to arp
      mode = Arp;
      menu_select = 1;
      break;

    case DIN_CFG:
      mode = Cfg;
      menu_select = 1;
      break;

    // Edit submenus are directly reachable from navigation modes.
    // In submenu edit modes, these keys must remain SOFT_EDIT_1..5.
    case DIN_OSCILLATORS:
      if (allow_submenu_shortcuts)
      {
        mode = Oscillators;
        menu_select = 1;
      }
      break;

    case DIN_FILTER:
      if (allow_submenu_shortcuts)
      {
        mode = Filter;
        menu_select = 1;
      }
      break;

    case DIN_ENVELOPES:
      if (allow_submenu_shortcuts)
      {
        mode = Envelopes;
        menu_select = 1;
      }
      break;

    case DIN_KEYBOARD:
      if (allow_submenu_shortcuts)
      {
        mode = Keyboard;
        menu_select = 1;
      }
      break;

    case DIN_MATRIX:
      if (allow_submenu_shortcuts)
      {
        mode = Matrix;
        menu_select = 1;
      }
      break;

    default:
      break;
  }

  if (menu_select)
  {
    unsigned char from_edit_hub = (unsigned char)(SoftPanel.Mode == Edit && SoftPanel.Page == SOFT_PAGE1);

    // Menu key press returns to the menu's landing page. ARP lands on its preset
    // hub (SOFT_PAGE6); K2/K4 there jump into the ARP/SEQ detail chain.
    SoftPanel.Page = (mode == Arp) ? SOFT_PAGE6 : SOFT_PAGE1;
    /* Avoid carrying Edit1..Edit5 into a new mode (stale encoder routing / hub edge cases). */
    SoftPanel.EditButton = Edit0;
    /* Same DIN as KEY1..5: do not run submenu handler for this press (navigation only). */
    if (from_edit_hub
        && (mode == Oscillators || mode == Filter || mode == Envelopes || mode == Keyboard || mode == Matrix))
    {
      SoftPanel.SuppressOneSoftButton = SoftPanel.Button;
      SoftPanel.SubmenuNavKeyBlink = 1;
    }
    else
    {
      SoftPanel.SuppressOneSoftButton = 255;
      SoftPanel.SubmenuNavKeyBlink = 0;
    }
    return mode;
  }

  // if the mode changes, reset the page to zero
  if (SoftPanel.Mode != mode)
    SoftPanel.Page = 0;
  return mode;
}


/////////////////////////////////////////////////////////////////////////////
//  Sets an unsigned value with saturation at zero and max.
//  Returns 0 if no change was made
/////////////////////////////////////////////////////////////////////////////
char SetEncoderValue(unsigned char *value, unsigned char max)
{
  if ((*value > 0 && *value < max) || (*value == 0 && SoftPanel.EncoderValue == 1) || (*value == max && SoftPanel.EncoderValue < 0))
  {
    *value += SoftPanel.EncoderValue;

    return 1;
  }
  else
    return 0;
}

/////////////////////////////////////////////////////////////////////////////
//  Sets an unsigned value with saturation at zero and max.
//  Returns 0 if no change was made
/////////////////////////////////////////////////////////////////////////////
int SetEncoderValue2(unsigned int *value, unsigned int max)
{
  if ((*value > 0 && *value < max) || (*value == 0 && SoftPanel.EncoderValue == 1) || (*value == max && SoftPanel.EncoderValue < 0))
  {
    *value += SoftPanel.EncoderValue;

    return 1;
  }
  else
    return 0;
}
/////////////////////////////////////////////////////////////////////////////
//  Sets 7bit signed value with saturation
//  Returns 0 if no change was made
/////////////////////////////////////////////////////////////////////////////
char SetEncoder7Signed(unsigned char *value)
{
  if (*value > 0 && *value < 63) // either direction
  {
    *value += SoftPanel.EncoderValue;
    return 1;
  }
  else if (*value == 0 && SoftPanel.EncoderValue == 1 )
  {
    *value += SoftPanel.EncoderValue;
    return 1;
  }
  else if (*value == 0 && SoftPanel.EncoderValue == -1 )
  {
    *value = 127;
    return 1;
  }
  else if (*value == 63 && SoftPanel.EncoderValue == -1) // step down from top of lower span
  {
    *value += SoftPanel.EncoderValue;
    return 1;
  }
  else if (*value == 63 && SoftPanel.EncoderValue == 1) // bridge lower span -> center -> upper span
  {
    *value = 64;
    return 1;
  }
  else if (*value == 64)
  {
    if (SoftPanel.EncoderValue == 1)
    {
      *value = 65;
      return 1;
    }
    if (SoftPanel.EncoderValue == -1)
    {
      *value = 63;
      return 1;
    }
    return 0;
  }
  else if (*value > 65 && *value < 127) // either direction
  {
    *value += SoftPanel.EncoderValue;
    return 1;
  }
  else if (*value == 127 && SoftPanel.EncoderValue == 1 )
  {
    *value = 0;
    return 1;
  }
  else if (*value == 127 && SoftPanel.EncoderValue == -1 )
  {
    *value += SoftPanel.EncoderValue;
    return 1;
  }
  else if (*value == 65 && SoftPanel.EncoderValue == 1 )
  {
    *value += SoftPanel.EncoderValue;
    return 1;
  }
  else if (*value == 65 && SoftPanel.EncoderValue == -1) // step down from upper span to center
  {
    *value = 64;
    return 1;
  }
  else if (*value > 127 && *value <= 255) // either direction // MAURO BUG solved
  {
    *value += SoftPanel.EncoderValue;
    return 1;
  }
  else
    return 0;
}
