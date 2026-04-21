#ifndef UI_SOFTKEY_SEMANTICS_H
#define UI_SOFTKEY_SEMANTICS_H

/*
 * Soft KEY1..5 column semantics per PanelMode + Page (documentation + helpers).
 * Kinds: None, Toggle, Range, Custom — see plan "Fixed UI/UX rules".
 * Range columns use encoder + DATA +/- (mirrored) when armed; Toggle uses momentary LED on ack.
 */

enum SoftKeyColumnKind_t
{
  SK_NONE = 0,
  SK_TOGGLE,
  SK_RANGE,
  SK_CUSTOM
};

/* Returns kind for KEY column 1..5 on current SoftPanel.Mode / Page (default SK_NONE). */
unsigned char SoftPanel_KeyColumnKind(unsigned char key_index_1_to_5);

/* True if DIN_OSCILLATORS..DIN_MATRIX may show ARMED LED for encoder column on this page. */
unsigned char SoftPanel_EncoderArmPinAllowed(unsigned char din_pin);

/*
 * DATA +/- should behave like one encoder tick (use "no button" path + EncoderValue).
 * Returns 0 = route as normal button; +1 / -1 = use pin 255 and this EncoderValue step.
 * Call with current SoftPanel.Mode / Page before SoftPanel_Handler mutates them.
 */
signed char SoftPanel_IncDecAsEncoderStep(unsigned char din_pin);

#endif
