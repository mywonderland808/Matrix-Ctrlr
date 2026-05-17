#include <SRIO_mxctr.h>
#include <avr/interrupt.h>
#include "din.h"
#include "define.h"
/*
 * contains macros common to MIOS8 and some coding hints
 * */
 
// cool functions :)
// https://github.com/paradajz/OpenDeck/blob/master/src/Firmware/core/helpers/BitManipulation.h
//
#define bitRead(value, bit) (((value) >> (bit)) & 0x01)
#define bitSet(value, bit) ((value) |= (1UL << (bit)))
#define bitClear(value, bit) ((value) &= ~(1UL << (bit)))
#define bitWrite(value, bit, bitvalue) (bitvalue ? bitSet(value, bit) : bitClear(value, bit))
#define invertByte(value) ((value) ^ 0xFF)

static volatile unsigned char led_toggle_layer[NBR_LED];
static volatile unsigned char led_selection_layer[NBR_LED];
static volatile unsigned char led_activity_layer[NBR_LED];
static volatile unsigned char led_committed_state[NBR_LED];
static volatile unsigned char led_write_layer = LED_LAYER_TOGGLE;
static volatile unsigned char led_layers_initialized = 0;

static unsigned char LED_IsPrimaryModePin(unsigned char pin)
{
  return (pin == DOUT_PATCH_SELECT || pin == DOUT_EDIT || pin == DOUT_ARP || pin == DOUT_CFG);
}

static void LED_InitLayersIfNeeded(void)
{
  if (led_layers_initialized)
    return;

  for (unsigned char i = 0; i < NBR_LED; ++i)
  {
    led_toggle_layer[i] = 0;
    led_selection_layer[i] = 0;
    led_activity_layer[i] = 0;
    led_committed_state[i] = 0;
  }
  led_layers_initialized = 1;
}

static unsigned char LED_ResolvePinState(unsigned char pin)
{
  if (pin >= NBR_LED)
    return 0;
  // Primary mode LEDs are selection-owned only: exactly one active mode at a time.
  if (LED_IsPrimaryModePin(pin))
    return led_selection_layer[pin] ? 1 : 0;
  if (led_activity_layer[pin])
    return 1;
  if (led_selection_layer[pin])
    return 1;
  if (led_toggle_layer[pin])
    return 1;
  return 0;
}

void LED_SetWriteLayer(unsigned char layer)
{
  LED_InitLayersIfNeeded();
  if (layer > LED_LAYER_ACTIVITY)
    return;
  led_write_layer = layer;
}

unsigned char LED_GetWriteLayer(void)
{
  LED_InitLayersIfNeeded();
  return led_write_layer;
}

void LED_ClearLayer(unsigned char layer)
{
  LED_InitLayersIfNeeded();
  unsigned char *target = led_selection_layer;
  if (layer == LED_LAYER_TOGGLE)
    target = led_toggle_layer;
  else if (layer == LED_LAYER_ACTIVITY)
    target = led_activity_layer;

  for (unsigned char i = 0; i < NBR_LED; ++i)
    target[i] = 0;
}

/* Push resolved layer state to the LED shift register. cli/sei (avr/interrupt.h) mask
   interrupts for this loop: Timer/MIDI/DIN ISRs also write led_*_layer[] and must not
   interleave with a partial commit or led_committed_state would diverge from hardware. */
void LED_HardwarePinWrite(unsigned char ledPin, unsigned char on)
{
  if (ledPin >= NBR_LED)
    return;

  const unsigned char ledState = on ? 1 : 0;
  LED_InitLayersIfNeeded();
  cli();
  SR.Led_Pin_Write(ledPin, ledState);
  led_committed_state[ledPin] = ledState;
  sei();
}

void LED_ForceAllOff(void)
{
  LED_ClearLayer(LED_LAYER_TOGGLE);
  LED_ClearLayer(LED_LAYER_SELECTION);
  LED_ClearLayer(LED_LAYER_ACTIVITY);
  LED_InitLayersIfNeeded();
  cli();
  for (unsigned char pin = 0; pin < NBR_LED; ++pin)
  {
    SR.Led_Pin_Write(pin, 0);
    led_committed_state[pin] = 0;
  }
  sei();
}

void LED_Commit(void)
{
  /* TestMode drives SR directly; layered commit would clear hardware feedback. */
  if (inTest)
    return;

  /* Patch/mode layers may be primed during Boot; keep hardware dark until settle ends. */
  if (UI_BootUiSettleActive())
  {
    LED_InitLayersIfNeeded();
    cli();
    for (unsigned char pin = 0; pin < NBR_LED; ++pin)
    {
      if (led_committed_state[pin] != 0)
      {
        SR.Led_Pin_Write(pin, 0);
        led_committed_state[pin] = 0;
      }
    }
    sei();
    return;
  }

  LED_InitLayersIfNeeded();
  cli();
  for (unsigned char pin = 0; pin < NBR_LED; ++pin)
  {
    unsigned char resolved = LED_ResolvePinState(pin);
    if (resolved != led_committed_state[pin])
    {
      SR.Led_Pin_Write(pin, resolved);
      led_committed_state[pin] = resolved;
    }
  }
  sei();
}

////////////////////////////////////////////////////////////////////
//
////////////////////////////////////////////////////////////////////
void DOUT_PinSet(unsigned char dout_pin ,  unsigned char dout_pin_state)
{
  LED_InitLayersIfNeeded();
  if (dout_pin >= NBR_LED)
    return;

  if (led_write_layer == LED_LAYER_TOGGLE)
    led_toggle_layer[dout_pin] = dout_pin_state;
  else if (led_write_layer == LED_LAYER_ACTIVITY)
    led_activity_layer[dout_pin] = dout_pin_state;
  else
    led_selection_layer[dout_pin] = dout_pin_state;
}

////////////////////////////////////////////////////////////////////
void DOUT_PinSet0(unsigned char dout_pin)
{
  DOUT_PinSet(dout_pin, 0);
}

////////////////////////////////////////////////////////////////////
void DOUT_PinSet1(unsigned char dout_pin)
{
  DOUT_PinSet(dout_pin, 1);
}

////////////////////////////////////////////////////////////////////
void DOUT_PinSet_Keypanel(unsigned char key1_led, unsigned char key2_led, unsigned char key3_led, unsigned char key4_led, unsigned char key5_led, unsigned char key_page_led)
{
  unsigned char previous_layer = led_write_layer;
  LED_SetWriteLayer(LED_LAYER_SELECTION);
  DOUT_PinSet(DOUT_DCO, key1_led);
  DOUT_PinSet(DOUT_FILTER, key2_led);
  DOUT_PinSet(DOUT_ENV, key3_led);
  DOUT_PinSet(DOUT_KBD, key4_led);
  DOUT_PinSet(DOUT_MATRIXMOD, key5_led);
  DOUT_PinSet(DOUT_PAGE, key_page_led);
  LED_SetWriteLayer(previous_layer);
}

////////////////////////////////////////////////////////////////////
unsigned char DOUT_PinGet(unsigned char pin)
{
  LED_InitLayersIfNeeded();
  return LED_ResolvePinState(pin);
}

////////////////////////////////////////////////////////////////////
void LCD_CursorSet(unsigned char cell)
{
  // void LCD_CursorSet(unsigned char pos)
  //sets the text cursor on LCD screen
  //0x00-0x3f: first line
  //0x40-0x7f: second line

  int row, col;
  if (cell < 0x40) {
    row = 0;
    col = cell;
  } else {
    row = 1;
    col = cell - 0x40;
  }
  lcd.setCursor(col, row);
}


////////////////////////////////////////////////////////////////////
void LCD_Clear(void)
{
  lcd.clear(); // tres lent


//// even slower:
//  lcd.setCursor(0, 0);
//  lcd.print(F("                    "));
//  lcd.setCursor(0, 1);
//  lcd.print(F("                    "));
}

////////////////////////////////////////////////////////////////////
void LCD_PrintBCD3(int value)
{
  if (value < 100) {
    lcd.print(" ");
    if (value < 10)
      lcd.print(" ");
    lcd.print(value, DEC);
  } else {
    lcd.print(value, DEC);
  }
}


////////////////////////////////////////////////////////////////////
void LCD_PrintBCD2(int value)
{
  if (value < 10) {
    lcd.print(" ");
    lcd.print(value, DEC);
  } else {
    lcd.print(value, DEC);
  }
}


////////////////////////////////////////////////////////////////////
void LCD_PrintBCD1(int value)
{
  lcd.print(value, DEC);
}


////////////////////////////////////////////////////////////////////
void LCD_PrintChar(char caractere)
{
  lcd.print(caractere);
}


////////////////////////////////////////////////////////////////////
void LCD_PrintCString( String msg)
{
  lcd.print (msg);
}

////////////////////////////////////////////////////////////////////
void LCD_PrintHex2(unsigned char data)
{
  lcd.print (data, HEX);
}
