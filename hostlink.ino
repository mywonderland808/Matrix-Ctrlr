#include "hostlink.h"
#include "memo.h"
#include "lcd.h"
#include "define.h"
#include "mclock.h"
#include "Display.h" /* UI_TempMessageActive */

enum HostLinkParseState
{
  HOSTLINK_WAIT_MAGIC0 = 0,
  HOSTLINK_WAIT_MAGIC1,
  HOSTLINK_WAIT_CMD,
  HOSTLINK_WAIT_BANK,
  HOSTLINK_WAIT_PATCH,
  HOSTLINK_WAIT_LEN,
  HOSTLINK_WAIT_PAYLOAD,
  HOSTLINK_WAIT_CHECKSUM,
};

typedef struct
{
  unsigned char command;
  unsigned char bank;
  unsigned char patch;
  unsigned char payload_length;
  unsigned char payload[HOSTLINK_PAYLOAD_VOICE];
} HostLinkPendingPacket;

static HostLinkParseState hostlink_state = HOSTLINK_WAIT_MAGIC0;
static unsigned char hostlink_command;
static unsigned char hostlink_bank;
static unsigned char hostlink_patch;
static unsigned char hostlink_payload_length;
static unsigned char hostlink_payload_index;
static unsigned char hostlink_checksum_expected;
static unsigned char hostlink_payload[HOSTLINK_PAYLOAD_VOICE];
static HostLinkPendingPacket hostlink_pending_packet;
static bool hostlink_pending_valid;
static bool hostlink_in_handler;

bool hostlink_import_active;

static bool hostlink_result_lcd_hold;

static void hostlink_handle_packet(void);

static unsigned char hostlink_xor(unsigned char seed, unsigned char value)
{
  return seed ^ value;
}

static void hostlink_reset_parser(void)
{
  hostlink_state = HOSTLINK_WAIT_MAGIC0;
  hostlink_payload_index = 0;
}

static void hostlink_reply_ok(void)
{
  Serial.write((unsigned char)'O');
  Serial.write((unsigned char)'K');
  Serial.write((unsigned char)'\n');
}

static void hostlink_reply_err(const __FlashStringHelper *reason)
{
  Serial.print(F("ERR "));
  Serial.println(reason);
}

static unsigned char hostlink_slot_valid(unsigned char bank, unsigned char patch)
{
  if (bank < HOSTLINK_IMPORT_BANK_FIRST || bank > HOSTLINK_IMPORT_BANK_LAST)
    return 0;
  if (patch >= HOSTLINK_IMPORT_PATCH_COUNT)
    return 0;
  return 1;
}

static void hostlink_queue_pending_packet(void)
{
  unsigned char payloadIndex;

  hostlink_pending_packet.command = hostlink_command;
  hostlink_pending_packet.bank = hostlink_bank;
  hostlink_pending_packet.patch = hostlink_patch;
  hostlink_pending_packet.payload_length = hostlink_payload_length;
  for (payloadIndex = 0; payloadIndex < hostlink_payload_length; payloadIndex++)
    hostlink_pending_packet.payload[payloadIndex] = hostlink_payload[payloadIndex];
  hostlink_pending_valid = true;
}

static void hostlink_load_pending_packet(void)
{
  unsigned char payloadIndex;

  hostlink_command = hostlink_pending_packet.command;
  hostlink_bank = hostlink_pending_packet.bank;
  hostlink_patch = hostlink_pending_packet.patch;
  hostlink_payload_length = hostlink_pending_packet.payload_length;
  for (payloadIndex = 0; payloadIndex < hostlink_payload_length; payloadIndex++)
    hostlink_payload[payloadIndex] = hostlink_pending_packet.payload[payloadIndex];
}

static void hostlink_dispatch_pending_if_ready(void)
{
  if (!hostlink_pending_valid || hostlink_in_handler)
    return;

  hostlink_pending_valid = false;
  hostlink_load_pending_packet();
  hostlink_handle_packet();
}

bool HostLink_ResultMessageActive(void)
{
  if (!hostlink_result_lcd_hold)
    return false;
  if (UI_TempMessageActive())
    return true;
  hostlink_result_lcd_hold = false;
  return false;
}

static bool hostlink_require_import_active(void)
{
  if (hostlink_import_active)
    return true;
  hostlink_reply_err(F("not active"));
  return false;
}

static void hostlink_finish_import_session(bool importCancelled)
{
  if (importCancelled)
  {
    LCD_PrintRow(0, F("Import cancelled    "));
    LCD_PrintRow(1, F("Ready for use       "));
  }
  else
  {
    LCD_PrintRow(0, F("Factory import done "));
    LCD_PrintRow(1, F("Banks 2-9 on stick  "));
  }
  hostlink_result_lcd_hold = true;
  elapsedTime = 0;
  /* OK before resume: uClock.start() -> onClockStart() must not print send_start first */
  hostlink_reply_ok();
  hostlink_import_active = false;
  mClock_ResumeAfterHostImport();
}

void HostLink_ImportShowProgress(unsigned char bank, unsigned char patch)
{
  unsigned int slotIndex;
  unsigned char percentComplete;
  unsigned char barGraphValue;
  unsigned char row0Column;

  if (bank < HOSTLINK_IMPORT_BANK_FIRST)
    slotIndex = 1u;
  else
    slotIndex = (unsigned int)(bank - HOSTLINK_IMPORT_BANK_FIRST) * HOSTLINK_IMPORT_PATCH_COUNT
                + (unsigned int)patch + 1u;
  if (slotIndex > HOSTLINK_IMPORT_TOTAL)
    slotIndex = HOSTLINK_IMPORT_TOTAL;

  percentComplete = (unsigned char)((slotIndex * 100u) / HOSTLINK_IMPORT_TOTAL);
  barGraphValue = (unsigned char)((unsigned int)percentComplete * 127u / 100u);

  if (percentComplete >= 100)
    LCD_PrintRow(0, F("Import complete 100%"));
  else
  {
    lcd.setCursor(0, 0);
    lcd.print(F("Import B"));
    LCD_PrintBCD1(bank);
    lcd.print(F(" / P"));
    row0Column = 13;
    if (patch < 10)
    {
      lcd.print(patch);
      row0Column++;
    }
    else
    {
      lcd.print(patch / 10);
      lcd.print(patch % 10);
      row0Column += 2;
    }
    lcd.print(' ');
    row0Column++;
    lcd.print(percentComplete);
    if (percentComplete >= 10)
      row0Column += 2;
    else
      row0Column++;
    lcd.print('%');
    row0Column++;
    LCD_PadRow(0, row0Column);
  }

  LCD_DisplayBarGraph(UNSIGNED7, barGraphValue, 0, LCD_BARGRAPH_SEGMENT_COUNT_FULL);

  elapsedTime = 0;
}

static void hostlink_handle_packet(void)
{
  hostlink_in_handler = true;

  switch (hostlink_command)
  {
    case HOSTLINK_CMD_PING:
      hostlink_reply_ok();
      break;

    case HOSTLINK_CMD_BEGIN:
      hostlink_import_active = true;
      mClock_SuspendForHostImport();
      LCD_Clear();
      LCD_PrintRow(0, F("USB factory import  "));
      LCD_PrintRow(1, F("Waiting for host    "));
      elapsedTime = 0;
      hostlink_reply_ok();
      break;

    case HOSTLINK_CMD_END:
      if (!hostlink_require_import_active())
        break;
      hostlink_finish_import_session(false);
      break;

    case HOSTLINK_CMD_CANCEL:
      if (!hostlink_import_active)
      {
        hostlink_reply_ok();
        break;
      }
      hostlink_finish_import_session(true);
      break;

    case HOSTLINK_CMD_TONE:
      if (!hostlink_require_import_active())
        break;
      if (!hostlink_slot_valid(hostlink_bank, hostlink_patch))
      {
        hostlink_reply_err(F("bank"));
        break;
      }
      if (hostlink_payload_length != HOSTLINK_PAYLOAD_TONE)
      {
        hostlink_reply_err(F("tone len"));
        break;
      }
      HostLink_ImportShowProgress(hostlink_bank, hostlink_patch);
      PATCH_StoreTonePage(hostlink_bank, hostlink_patch, hostlink_payload);
      hostlink_reply_ok();
      break;

    case HOSTLINK_CMD_VOICE:
      if (!hostlink_require_import_active())
        break;
      if (!hostlink_slot_valid(hostlink_bank, hostlink_patch))
      {
        hostlink_reply_err(F("bank"));
        break;
      }
      if (hostlink_payload_length != HOSTLINK_PAYLOAD_VOICE)
      {
        hostlink_reply_err(F("voice len"));
        break;
      }
      HostLink_ImportShowProgress(hostlink_bank, hostlink_patch);
      PATCH_StoreHostImportPage(hostlink_bank, hostlink_patch, hostlink_payload);
      hostlink_reply_ok();
      break;

    default:
      hostlink_reply_err(F("cmd"));
      break;
  }

  hostlink_in_handler = false;
}

static void hostlink_deliver_packet(void)
{
  if (hostlink_in_handler)
    hostlink_queue_pending_packet();
  else
    hostlink_handle_packet();
}

void HostLink_Service(void)
{
  while (Serial.available() > 0)
  {
    const unsigned char incoming_byte = (unsigned char)Serial.read();

    switch (hostlink_state)
    {
      case HOSTLINK_WAIT_MAGIC0:
        if (incoming_byte == HOSTLINK_MAGIC0)
          hostlink_state = HOSTLINK_WAIT_MAGIC1;
        break;

      case HOSTLINK_WAIT_MAGIC1:
        if (incoming_byte == HOSTLINK_MAGIC1)
          hostlink_state = HOSTLINK_WAIT_CMD;
        else
          hostlink_state = HOSTLINK_WAIT_MAGIC0;
        break;

      case HOSTLINK_WAIT_CMD:
        hostlink_command = incoming_byte;
        hostlink_checksum_expected = incoming_byte;
        hostlink_state = HOSTLINK_WAIT_BANK;
        break;

      case HOSTLINK_WAIT_BANK:
        hostlink_bank = incoming_byte;
        hostlink_checksum_expected = hostlink_xor(hostlink_checksum_expected, incoming_byte);
        hostlink_state = HOSTLINK_WAIT_PATCH;
        break;

      case HOSTLINK_WAIT_PATCH:
        hostlink_patch = incoming_byte;
        hostlink_checksum_expected = hostlink_xor(hostlink_checksum_expected, incoming_byte);
        hostlink_state = HOSTLINK_WAIT_LEN;
        break;

      case HOSTLINK_WAIT_LEN:
        hostlink_payload_length = incoming_byte;
        hostlink_checksum_expected = hostlink_xor(hostlink_checksum_expected, incoming_byte);
        hostlink_payload_index = 0;
        if (hostlink_payload_length == 0)
          hostlink_state = HOSTLINK_WAIT_CHECKSUM;
        else if (hostlink_payload_length > HOSTLINK_PAYLOAD_VOICE)
        {
          hostlink_reply_err(F("len"));
          hostlink_reset_parser();
        }
        else
          hostlink_state = HOSTLINK_WAIT_PAYLOAD;
        break;

      case HOSTLINK_WAIT_PAYLOAD:
        hostlink_payload[hostlink_payload_index++] = incoming_byte;
        hostlink_checksum_expected = hostlink_xor(hostlink_checksum_expected, incoming_byte);
        if (hostlink_payload_index >= hostlink_payload_length)
          hostlink_state = HOSTLINK_WAIT_CHECKSUM;
        break;

      case HOSTLINK_WAIT_CHECKSUM:
        hostlink_reset_parser();
        if (incoming_byte != hostlink_checksum_expected)
        {
          hostlink_reply_err(F("checksum"));
          break;
        }
        hostlink_deliver_packet();
        break;

      default:
        hostlink_reset_parser();
        break;
    }
  }

  hostlink_dispatch_pending_if_ready();
}
