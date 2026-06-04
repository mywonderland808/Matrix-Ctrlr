#include "chaosmatrix.h"
#include "softpanel.h"
#include "din.h"
#include "ui_softkey_semantics.h"

static unsigned char din_for_key_index(unsigned char key_index_1_to_5)
{
  switch (key_index_1_to_5)
  {
    case 1: return DIN_OSCILLATORS;
    case 2: return DIN_FILTER;
    case 3: return DIN_ENVELOPES;
    case 4: return DIN_KEYBOARD;
    case 5: return DIN_MATRIX;
    default: return 255;
  }
}

unsigned char SoftPanel_KeyColumnKind(unsigned char key_index_1_to_5)
{
  unsigned char din = din_for_key_index(key_index_1_to_5);
  if (din == 255)
    return SK_NONE;

  if (SoftPanel.Mode == Filter && SoftPanel.Page == SOFT_PAGE1)
    return SK_TOGGLE;

  if (SoftPanel_EncoderArmPinAllowed(din))
    return SK_RANGE;

  if (SoftPanel.Mode == Oscillators && SoftPanel.Page == SOFT_PAGE1)
    return SK_TOGGLE;

  if (SoftPanel.Mode == Keyboard && SoftPanel.Page == SOFT_PAGE1)
    return SK_TOGGLE;

  return SK_CUSTOM;
}

unsigned char SoftPanel_EncoderArmPinAllowed(unsigned char din_pin)
{
  if (!DIN_IsSoftKeyRowPin(din_pin))
    return 0;

  switch (SoftPanel.Mode)
  {
    case Oscillators:
      if (SoftPanel.Page == SOFT_PAGE2)
        return (unsigned char)(din_pin == DIN_OSCILLATORS || din_pin == DIN_FILTER || din_pin == DIN_KEYBOARD);
      if (SoftPanel.Page == SOFT_PAGE3)
        return (unsigned char)(din_pin == DIN_OSCILLATORS || din_pin == DIN_FILTER || din_pin == DIN_ENVELOPES || din_pin == DIN_MATRIX);
      return 0;

    case Filter:
      if (SoftPanel.Page == SOFT_PAGE2)
        return (unsigned char)(din_pin == DIN_FILTER || din_pin == DIN_ENVELOPES || din_pin == DIN_KEYBOARD);
      return 0;

    case Envelopes:
      if (SoftPanel.Page == SOFT_PAGE1)
        return (unsigned char)(din_pin != DIN_OSCILLATORS);
      if (SoftPanel.Page == SOFT_PAGE2 || SoftPanel.Page == SOFT_PAGE3)
        return 1;
      return 0;

    case Keyboard:
      if (SoftPanel.Page == SOFT_PAGE1)
        return (unsigned char)(din_pin == DIN_OSCILLATORS || din_pin == DIN_FILTER || din_pin == DIN_KEYBOARD || din_pin == DIN_MATRIX);
      return 0;

    case Matrix:
      if (SoftPanel.Page == SOFT_PAGE1)
        return (unsigned char)(din_pin != DIN_KEYBOARD);
      if (SoftPanel.Page == SOFT_PAGE2)
        return (unsigned char)(din_pin == DIN_FILTER || din_pin == DIN_ENVELOPES || din_pin == DIN_MATRIX);
      if (SoftPanel.Page == SOFT_PAGE3)
        return 1;
      return 0;

    case Arp:
      if (SoftPanel.Page == SOFT_PAGE1)
        return 1;
      if (SoftPanel.Page == SOFT_PAGE2)
        return (unsigned char)(din_pin == DIN_OSCILLATORS || din_pin == DIN_MATRIX);
      if (SoftPanel.Page == SOFT_PAGE3)
        return (unsigned char)(din_pin == DIN_OSCILLATORS || din_pin == DIN_KEYBOARD);
      if (SoftPanel.Page == SOFT_PAGE4)
        return (unsigned char)(din_pin == DIN_FILTER || din_pin == DIN_ENVELOPES || din_pin == DIN_KEYBOARD || din_pin == DIN_MATRIX);
      return 0;

    case Cfg:
      if (SoftPanel.Page == SOFT_PAGE3)
        return (unsigned char)(din_pin == DIN_OSCILLATORS);
      if (SoftPanel.Page == SOFT_PAGE12
          || SoftPanel.Page == SOFT_PAGE13 || SoftPanel.Page == SOFT_PAGE14
          || SoftPanel.Page == SOFT_PAGE15 || SoftPanel.Page == SOFT_PAGE16)
        return (unsigned char)(din_pin != DIN_MATRIX);
      if (SoftPanel.Page == SOFT_PAGE2)
        return (unsigned char)(din_pin == DIN_OSCILLATORS);
      if (SoftPanel.Page == SOFT_PAGE24)
        return (unsigned char)(din_pin == DIN_OSCILLATORS || din_pin == DIN_KEYBOARD);
      if (SoftPanel.Page == SOFT_PAGE22)
        return 1;
      if (SoftPanel.Page == SOFT_PAGE4)
        return (unsigned char)(din_pin == DIN_MATRIX);
      if (SoftPanel.Page == SOFT_PAGE5)
        return (unsigned char)(din_pin == DIN_FILTER);
      return 0;

    case Patch:
    case Edit:
      return 0;

    default:
      return 0;
  }
}

signed char SoftPanel_IncDecAsEncoderStep(unsigned char din_pin)
{
  if (din_pin != DIN_INC && din_pin != DIN_DEC)
    return 0;

  const signed char step = (din_pin == DIN_INC) ? (signed char)1 : (signed char)-1;

  switch (SoftPanel.Mode)
  {
    case Oscillators:
    case Filter:
    case Envelopes:
    case Keyboard:
    case Matrix:
      return step;

    case Arp:
      if (SoftPanel.Page == SOFT_PAGE2)
        return 0;
      return step;

    case Patch:
      /* P1: +/- load preset (same as legacy SOFT_EDIT_INC/DEC), not encoder-only browse. */
      if (SoftPanel.Page == SOFT_PAGE3)
        return step;
      return 0;

    case Edit:
      if (SoftPanel.Page == SOFT_PAGE2 || SoftPanel.Page == SOFT_PAGE3)
        return step;
      return 0;

    case Cfg:
      if (SoftPanel.Page == SOFT_PAGE22)
        return 0;
      if (SoftPanel.Page == SOFT_PAGE24)
      {
        if (SoftPanel.EditButton == Edit1 || SoftPanel.EditButton == Edit4)
          return step;
        return 0;
      }
      if (SoftPanel.Page == SOFT_PAGE1 || SoftPanel.Page == SOFT_PAGE3
          || SoftPanel.Page == SOFT_PAGE51)
        return 0;
      return step;

    default:
      return 0;
  }
}
