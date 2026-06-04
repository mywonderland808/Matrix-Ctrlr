#ifndef device_h
#define device_h

// declare the Oberheim matrix hardware :
/* Hardware DIN: Core (MIDI3/Serial1) and Matrix A (MIDI1/Serial3) are IN+OUT; B/C/D are OUT-only.
   See docs/HARDWARE_MIDI_PORTS.md. Port A: M1000 masters capture, MST, GET reply path.
   B/C/D: outbound patch/MIDI only; DUMP Mst fan-out via per-port CFG DEV model. */
#define MATRIX_DEVICE_A 0 //0x0a // matrix connected to Serial1 
#define MATRIX_DEVICE_B 1 //0x0b // matrix connected to Serial2
#define MATRIX_DEVICE_C 2 //0x0c // matrix connected to Serial4
#define MATRIX_DEVICE_D 3 //0x0d // matrix connected to Serial5
/*
  #define matrix_model_A matrix_1000
  #define matrix_model_B matrix_1000
  #define matrix_model_C MATRIX_6
  #define matrix_model_D matrix_1000
*/
//// status of matrix_model
//typedef union {
//  struct {
//    unsigned ALL: 8;
//  };
//  struct {
//    unsigned A: 1;
//    unsigned B: 1;
//    unsigned C: 1;
//    unsigned D: 1;
//  };
//} matrix_model_t;
extern bool matrix_model_A;
extern bool matrix_model_B;
extern bool matrix_model_C;
extern bool matrix_model_D;

#define MATRIX_6    1		// 1 if Matrix6/6R , 0 if Matrix 1000
#define MATRIX_1000 0

/* Per-port type in int EEPROM @0x05–0x08: 0 = M1000, 1 = M6. Factory/FORMAT default is M1000;
   only byte value 1 selects M6 (erased 0xFF and any other value read as M1000). Set M6 in CFG DEV. */
static inline bool Matrix_ModelFromEepromByte(unsigned char storedValue)
{
  return (storedValue == (unsigned char)MATRIX_6) ? MATRIX_6 : MATRIX_1000;
}

//device var used in chaosmatrix.c and else
extern bool matrix_model; // selected device: MATRIX_6 or MATRIX_1000
extern unsigned char device; // set the Matrix Device A, B, C or D regarding i2c output
extern unsigned char router_device;	// define IIC port

extern unsigned char device_arp; // set the Matrix Device A, B, C or D regarding i2c output

// function to set the device :
extern void Matrix_Model_Init(void);

extern void Device_Select(unsigned char pin);
extern void Show_Selected_Device(unsigned char device);
extern void Device_Init(unsigned char device);
extern void Device_ApplyPortContext(unsigned char matrix_device);
extern void Router(unsigned char evnt0, unsigned char evnt1, unsigned char evnt2);
extern void Router_Arp(unsigned char evnt0, unsigned char evnt1, unsigned char evnt2);

/** Matrix MIDI UART (`INTERFACE_SERIAL*`) that drives this device (not Core). */
extern unsigned char Device_MatrixUart(unsigned char matrix_device);
extern bool Device_MatrixIs6(unsigned char matrix_device);

/** True only for MATRIX_DEVICE_A (only Matrix UART with hardware DIN RX on this PCB). */
extern bool Device_MatrixPortHasMidiIn(unsigned char matrix_device);

//extern matrix_model_t matrix_model;

#endif
