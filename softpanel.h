#ifndef softpanel_h
#define softpanel_h

#define SOFT_PAGE1 0
#define SOFT_PAGE2 1
#define SOFT_PAGE3 2
#define SOFT_PAGE4 3
#define SOFT_PAGE5 4
#define SOFT_PAGE6 5

#define SOFT_PAGE12 12
#define SOFT_PAGE13 13
#define SOFT_PAGE14 14
#define SOFT_PAGE15 15
#define SOFT_PAGE16 16
#define SOFT_PAGE17 17
#define SOFT_PAGE22 22
#define SOFT_PAGE23 23
#define SOFT_PAGE24 24
#define SOFT_PAGE31 31
#define SOFT_PAGE32 32
#define SOFT_PAGE41 41
#define SOFT_PAGE42 42
#define SOFT_PAGE50 50  /* legacy id; CONFIGURE SYS uses SOFT_PAGE51 directly */
#define SOFT_PAGE51 51  /* EEPROM format / maintenance (CFG KEY5 SYS) */
#define SOFT_PAGE52 52
#define SOFTPANEL_PIN_NONE 255

void SoftPanel_Init(void);
void SoftPanel_DisplayHandler(void);
void SoftPanel_RefreshPageLed(void);
void SoftPanel_Handler(unsigned char pin, signed char encval);
/* After external patch/buffer load: drop KEY arm/activity overlays; LCD refresh via RefreshSoftPanel. */
void SoftPanel_ClearKeyArmOverlays(void);
/* Call when a KEY1..KEY5 press performed real work (DIN activity LED is gated on this). */
void SoftPanel_AckSoftKeyActivity(void);
char SetEncoderValue(unsigned char *value, unsigned char max);
int SetEncoderValue2(unsigned int *value, unsigned int max);
char SetEncoder7Signed(unsigned char *value);

enum PanelMode_t
{
  Patch,
  //	Patch_Page2,
  Edit,
  Oscillators,
  Filter,
  Envelopes,
  Keyboard,
  Matrix,
  Arp, 
  Cfg,
  Device
};

enum EditButton_t
{
  Edit0,    // no button selected
  Edit1,
  Edit2,
  Edit3,
  Edit4,
  Edit5,
  EditShift,
  EditAlt,
  EditArp,
  EditCfg,
  EditInc,
  EditDec,
  EditEncClic,
  EditDeviceA,
  EditDeviceB,
  EditDeviceC,
  EditDeviceD
  
};

typedef struct
{
  enum PanelMode_t Mode;
  enum PanelMode_t LastMode;
  unsigned char Page;             // current page number
  unsigned char LastPage;         // last page number
  unsigned char IsNewPage;        // 1=yes, 0=no was the page recently changed?
  unsigned char Button;           // recent button push
  signed char   EncoderValue;     // encoder increment value
  enum EditButton_t EditButton;   // current selected edit button for the encoder
  unsigned char SoftKeyFxAck;     /* 1: last KEY-row press had effect (momentary LED after handler) */
  unsigned char SubmenuNavKeyBlink; /* 1: Edit hub KEY opened submenu (handler suppressed; still show activity) */
  unsigned char SuppressOneSoftButton; /* 0xFF off; else consume matching DIN once (Edit hub submenu nav) */
  unsigned char Selected_Osc;
  unsigned char Selected_Env;
  unsigned char Selected_LFO;
  unsigned char Selected_Ramp;
  unsigned char Selected_MatrixBus;

} SoftPanel_t;
extern SoftPanel_t SoftPanel;

//extern enum PanelMode_t SoftPanelMode;

#endif
