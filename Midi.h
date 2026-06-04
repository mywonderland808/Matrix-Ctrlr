#ifndef midi_h
#define midi_h

extern volatile bool MIDI_Incoming; /* cleared in timer3Isr (activity LED); set from MIDI callbacks */
extern bool MIDI_ReceivingEditBuffer;
extern bool MIDI_ReceivingBank;
extern byte MIDI_PatchReceiveMode;
extern byte MIDI_CHANNEL;

#define MIDI_PATCH_RX_STORE 0
#define MIDI_PATCH_RX_TRANSIENT 1

void MIDI_Init(void);
extern void MIDI_SendSysex(unsigned char interface, byte* sysex);
void MIDI_SendChannel(void);
void MIDI_SendPatchProgram(unsigned char interface, unsigned char program);
void MIDI_SendPatchNumber(unsigned char interface, unsigned char bank, unsigned char program);
void MIDI_RequestCurrentEditBuffer(unsigned char device, unsigned char interface);
void MIDI_RequestSinglePatch(unsigned char interface, unsigned char program);
void MIDI_SetPatchReceiveMode(byte mode);
void MIDI_RequestMasterParameters(unsigned char interface);
void MIDI_BankRequest(unsigned char interface, unsigned char bank_req);
void MIDI_SendVoiceParam(unsigned char interface, unsigned char param, unsigned char value, bool midiThru);
void MIDI_SendDelayedVoiceParam(unsigned char param, unsigned char value);
void MIDI_HandleDelayedVoiceParam(unsigned char interface, bool midiThru);
void MIDI_SendMatrixModParam(unsigned char mmbus, unsigned char mmsrc, unsigned char mmdest, unsigned char value);
void MIDI_HandleMatrixModTransmitDelay(unsigned char interface);
void MIDI_HandleFilterSustainTransmitDelay(unsigned char interface);
void MIDI_SendSustainBuffer(unsigned char value);
void MIDI_Send_BreathController(unsigned char interface, unsigned char value);
void MIDI_SetBank(unsigned char interface, unsigned char bank);

void MatrixDevice_SendNoteOn(unsigned char matrixDevice, byte pitch, byte velocity, byte channel);
void MatrixDevice_SendNoteOff(unsigned char matrixDevice, byte pitch, byte velocity, byte channel);

//void MIDI_SavePatch(unsigned char banksaved, unsigned char programsaved);
void MIDI_SendCC(unsigned char pin, unsigned int pin_value);
void MIDI_EnterRemoteEdit(unsigned char interface);

// void MIDI_SendSysex(unsigned char interface, byte *sysex); // unused — removed

extern void MIDI_SendControlMessages(unsigned char deviceCC, unsigned char param, unsigned char value);
extern void MIDI_Control2Sysex( unsigned char evnt0, unsigned char param, unsigned char evnt2);

void MIDI_HandleRequestData(unsigned char byte);
void MIDI_HandleRemoteParameterEdit(unsigned char byte);
void MIDI_HandleRemoteModulationEdit(unsigned char byte);

#endif
