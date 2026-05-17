#ifndef HOSTLINK_H
#define HOSTLINK_H

/* USB serial (Serial @ 115200) host protocol for bankstick factory import.
   Framed packet: MC + cmd + bank + patch + len + payload[len] + XOR checksum.
   Host tool: tools/import_patchfactory_serial.py
   After END/CANCEL, hostlink is idle; normal panel/MIDI operation is unchanged. */

#define HOSTLINK_MAGIC0 0x4Du /* 'M' */
#define HOSTLINK_MAGIC1 0x43u /* 'C' */

#define HOSTLINK_CMD_PING 0x00u
#define HOSTLINK_CMD_TONE 0x01u   /* payload 126: bytes 8..133 -> mem_0/2 only */
#define HOSTLINK_CMD_VOICE 0x02u  /* payload 134: tone + name + default Ctrlr metadata */
#define HOSTLINK_CMD_BEGIN 0x10u
#define HOSTLINK_CMD_END 0x11u
#define HOSTLINK_CMD_CANCEL 0x12u

#define HOSTLINK_PAYLOAD_VOICE 134u
#define HOSTLINK_PAYLOAD_TONE 126u

/* Factory import targets ROM banks 2-9 (100 patches each). */
#define HOSTLINK_IMPORT_BANK_FIRST 2u
#define HOSTLINK_IMPORT_PATCH_COUNT 100u
#define HOSTLINK_IMPORT_BANK_COUNT 8u
#define HOSTLINK_IMPORT_BANK_LAST \
  (HOSTLINK_IMPORT_BANK_FIRST + HOSTLINK_IMPORT_BANK_COUNT - 1u)
#define HOSTLINK_IMPORT_TOTAL \
  (HOSTLINK_IMPORT_BANK_COUNT * HOSTLINK_IMPORT_PATCH_COUNT)

void HostLink_Service(void);
void HostLink_ImportShowProgress(unsigned char bank, unsigned char patch);
bool HostLink_ResultMessageActive(void);

/* True between BEGIN and END/CANCEL; blocks soft-panel LCD and stray Serial. */
extern bool hostlink_import_active;

#endif
