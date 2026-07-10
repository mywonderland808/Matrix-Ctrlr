//#include <cmios.h>
#include "device.h"
//#include "main.h"
#include "din.h"
#include "Midi.h"
#include "chaosmatrix.h"
//#include "arp.h"
#include "ui_patch.h"
#include "ui_arp.h"
#include "memo.h"
#include "arp.h"
#include <EEPROM.h>

//matrix_model_t matrix_model;
bool matrix_model_A;
bool matrix_model_B;
bool matrix_model_C;
bool matrix_model_D;
bool matrix_model; // indicate if matrix6 or 1000
unsigned char device; // matrix hardware var : define Matrix1000 connected to i2c output (up to 4 matrix1000 is possible)
unsigned char router_device;	// define IIC port
unsigned char device_arp;

/* Global device + UART + matrix_model for one port (no bankstick save / LED). */
void Device_ApplyPortContext(unsigned char matrix_device)
{
  device = matrix_device;
  switch (matrix_device)
  {
    case MATRIX_DEVICE_A:
      INTERFACE_SERIAL = INTERFACE_SERIAL1;
      matrix_model = matrix_model_A;
      break;

    case MATRIX_DEVICE_B:
      INTERFACE_SERIAL = INTERFACE_SERIAL2;
      matrix_model = matrix_model_B;
      break;

#if SOFTSERIAL_ENABLED
    case MATRIX_DEVICE_C:
      INTERFACE_SERIAL = INTERFACE_SERIAL4;
      matrix_model = matrix_model_C;
      break;

    case MATRIX_DEVICE_D:
      INTERFACE_SERIAL = INTERFACE_SERIAL5;
      matrix_model = matrix_model_D;
      break;
#endif

    default:
      break;
  }
}

//////////////////////////////////////////////////////////////////////////////
// initiate devices on boot (last device used days before)
//////////////////////////////////////////////////////////////////////////////
void Device_Init(unsigned char deviceIndex)
{
  Device_ApplyPortContext(deviceIndex);

  if (matrix_model == MATRIX_6)
    MIDI_EnterRemoteEditMode(INTERFACE_SERIAL);

  Show_Selected_Device(device);

#if DEBUG_device
  Serial.print(F("Device_Init() "));
  Serial.print(F("/ read intEEPROM_addr[")); Serial.print(EEPROM_DEVICE, DEC); Serial.print(F("] is device : ")); Serial.println(device + 0x0a, HEX);
  Serial.println();
#endif
}

/////////////////////////////////////////////////////////////////////////////
/// define if M1000 or M6 on A B C or D
////////////////////////////////////////////////////////////////////////////
void Matrix_Model_Init(void)
{
  matrix_model_A = Matrix_ModelFromEepromByte(EEPROM.read(EEPROM_MATRIX_MODEL_A));
  matrix_model_B = Matrix_ModelFromEepromByte(EEPROM.read(EEPROM_MATRIX_MODEL_B));
  matrix_model_C = Matrix_ModelFromEepromByte(EEPROM.read(EEPROM_MATRIX_MODEL_C));
  matrix_model_D = Matrix_ModelFromEepromByte(EEPROM.read(EEPROM_MATRIX_MODEL_D));

#if DEBUG_device
  Serial.print(F("Matrix_Model_Init() / "));
  Serial.print(F("device A is "));
  if (matrix_model_A) Serial.print(F("Matrix6 / ")); else Serial.print(F("Matrix1000 / "));
  Serial.print(F("device B is "));
  if (matrix_model_B) Serial.print(F("Matrix6 / ")); else Serial.print(F("Matrix1000 / "));
  Serial.print(F("device C is "));
  if (matrix_model_C) Serial.print(F("Matrix6 / ")); else Serial.print(F("Matrix1000 / "));
  Serial.print(F("device D is "));
  if (matrix_model_D) Serial.print(F("Matrix6")); else Serial.print(F("Matrix1000"));
  Serial.println();
#endif
}

/////////////////////////////////////////////////////////////////////////////
/// Define device
////////////////////////////////////////////////////////////////////////////
void Device_Select(unsigned char pin)  // unsigned char Device_Select(unsigned char pin) return device;
{
  unsigned char previousDevice = device;

  RefreshSoftPanel = true;

  switch (pin)
  {
    case DIN_MATRIX_A:
      Device_ApplyPortContext(MATRIX_DEVICE_A);
      break;

    case DIN_MATRIX_B:
      Device_ApplyPortContext(MATRIX_DEVICE_B);
      break;

    case DIN_MATRIX_C:
      Device_ApplyPortContext(MATRIX_DEVICE_C);
      break;

    case DIN_MATRIX_D:
      Device_ApplyPortContext(MATRIX_DEVICE_D);
      break;

    default:
      break;
  }

#if DEBUG_device
  Serial.print(F("Device_Select() / "));
  Serial.print(F("device is ")); Serial.print(device + 0x0a, HEX); //Serial.print(F(", written in ROM addr = ")); Serial.println(EEPROM_DEVICE);
  if (matrix_model == MATRIX_6)
    Serial.println(F(" & model is Matrix 6 "));
  else
    Serial.println(F(" & model is Matrix 1000 "));
#endif

  if (previousDevice != device)
  {
    Write_Patch_To_BS(previousDevice, uBank[previousDevice], uPatch[previousDevice]);
    UI_Patch_CancelBrowsePreview();
  }

  ChooseEditBufferOrig(device);
  UI_Patch_MarkRamSyncedWithDisplayedSlot(device);
  /* ARP/SEQ are global presets now: device switch clears transport but keeps musical state. */
  UI_Arp_ResetRuntime();

  // store in eeprom which device is edited -> NO, only when a patch is saved , don't use too much write.eeprom

  // sends the patch >>> definitely not! otherwise we lose settings and cut notes
  //  SendEditBuffer();

  // define which EditBuffer[device] to use >> uh ??? automatically done at function start by device variable

  // set interface
  switch (device)
  {
    case MATRIX_DEVICE_A:
      INTERFACE_SERIAL = INTERFACE_SERIAL1;
      break;

    case MATRIX_DEVICE_B:
      INTERFACE_SERIAL = INTERFACE_SERIAL2;
      break;

#if SOFTSERIAL_ENABLED
    case MATRIX_DEVICE_C:
      INTERFACE_SERIAL = INTERFACE_SERIAL4;
      break;

    case MATRIX_DEVICE_D:
      INTERFACE_SERIAL = INTERFACE_SERIAL5;
      break;
#endif

    default:
      break;
  }
#if DEBUG_device
  Serial.print(F("interface serial = ")); Serial.println(INTERFACE_SERIAL, DEC); 
#endif

  // send a special sysex if device is a Matrix6 in order to receive Livepanel order
  if (matrix_model == MATRIX_6)
    MIDI_EnterRemoteEditMode(INTERFACE_SERIAL);


  // Device A–D LEDs + live-panel DIN LED refresh.
  Show_Selected_Device(device);
  UpdateDinStates();
  // update display if in Patch, Edit, etc mode :
  if (!UI_TempMessageActive())
    SoftPanel_DisplayHandler();

}

////////////////////////////////////////////////////////////////////////////
//manage Led A B C D of selected Matrix device
///////////////////////////////////////////////////////////////////////////
void Show_Selected_Device(unsigned char device)
{
#if DEBUG_device
  Serial.print(F("Show_Selected_Device()/ LED_DEVICE On is : ")); Serial.println(device + 0x0A, HEX);
  Serial.println();
#endif
  LED_SetWriteLayer(LED_LAYER_TOGGLE);

  switch (device) {
    case MATRIX_DEVICE_A: //
      DOUT_PinSet1(DIN_ConfigMap[DIN_MATRIX_A].dout_pin); // set the A LED On
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_B].dout_pin); // rest is Off
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_C].dout_pin);
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_D].dout_pin);
      break;

    case MATRIX_DEVICE_B: //
      DOUT_PinSet1(DIN_ConfigMap[DIN_MATRIX_B].dout_pin); // set the B LED On
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_A].dout_pin); // rest is Off
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_C].dout_pin);
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_D].dout_pin);
      break;

    case MATRIX_DEVICE_C: //
      DOUT_PinSet1(DIN_ConfigMap[DIN_MATRIX_C].dout_pin); // set the C LED On
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_A].dout_pin);
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_B].dout_pin);
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_D].dout_pin);
      break;

    case MATRIX_DEVICE_D: //
      DOUT_PinSet1(DIN_ConfigMap[DIN_MATRIX_D].dout_pin); // set the D LED On
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_A].dout_pin);
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_B].dout_pin);
      DOUT_PinSet0(DIN_ConfigMap[DIN_MATRIX_C].dout_pin);
      break;
  }
  LED_SetWriteLayer(LED_LAYER_SELECTION);
}

////////////////////////////////////////////////////////////////////////////
// Manage EditBufferOrig[] when you switch device
///////////////////////////////////////////////////////////////////////////
void ChooseEditBufferOrig(unsigned char device)
{
#if DEBUG_device
  Serial.print(F("ChooseEditBufferOrig()")); Serial.print(F("/ device = ")); Serial.println(device + 0x0a, HEX);
#endif

  Read_Patch_From_BS(device, uBank[device], uPatch[device]); // read into BS
}

void ChooseUnisonDetuneOrig(unsigned char device)
{
  UnisonDetune[device] = UnisonDetuneOrig;
}
/////////////////////////////////////////////////////////////////
// Copy EditBufferOrig into EditBuffer
////////////////////////////////////////////////////////////////
void CopyEditBufferOrigToEditBuffer(unsigned char device)
{
#if DEBUG_device
  Serial.print(F("CopyEditBufferOrigToEditBuffer()")); Serial.print(F("/ device = ")); Serial.println(device + 0x0a, HEX);
#endif

  for (unsigned char i = 0; i < 134; ++i)
    EditBuffer[device][i] = EditBufferOrig[i];
  //memcpy(EditBuffer[device], EditBufferOrig, 134); // more C langage ;)
}

unsigned char Device_MatrixUart(unsigned char matrix_device)
{
  switch (matrix_device)
  {
    case MATRIX_DEVICE_A:
      return INTERFACE_SERIAL1;
    case MATRIX_DEVICE_B:
      return INTERFACE_SERIAL2;
#if SOFTSERIAL_ENABLED
    case MATRIX_DEVICE_C:
      return INTERFACE_SERIAL4;
    case MATRIX_DEVICE_D:
      return INTERFACE_SERIAL5;
#endif
    default:
      return INTERFACE_SERIAL1;
  }
}

bool Device_MatrixPortHasMidiIn(unsigned char matrix_device)
{
  return matrix_device == MATRIX_DEVICE_A;
}

bool Device_MatrixIs6(unsigned char matrix_device)
{
  switch (matrix_device)
  {
    case MATRIX_DEVICE_A:
      return matrix_model_A == MATRIX_6;
    case MATRIX_DEVICE_B:
      return matrix_model_B == MATRIX_6;
#if SOFTSERIAL_ENABLED
    case MATRIX_DEVICE_C:
      return matrix_model_C == MATRIX_6;
    case MATRIX_DEVICE_D:
      return matrix_model_D == MATRIX_6;
#endif
    default:
      return false;
  }
}
