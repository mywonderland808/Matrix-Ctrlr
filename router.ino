#include "ui_arp.h"
#include "ui_cfg.h"
#include "softpanel.h"
#include "ui_patch.h"
#include "device.h"
#include "Midi.h"
#include "define.h"
#include "arp.h"
#include "seq.h"
#include "oner.h"

typedef enum {
  ROUTER_SYSEX_SRC_CORE_IN = 0,
  ROUTER_SYSEX_SRC_MATRIX_A_IN = 1,
} router_sysex_rx_src_t;

static router_sysex_rx_src_t router_sysex_rx_src = ROUTER_SYSEX_SRC_CORE_IN;

/* Set when a full patch/edit-buffer SysEx was merged; Matrix DIN handler uses this to avoid
   restoring UI `device`/`INTERFACE_SERIAL` away from port A after a GET. */
static unsigned char router_mx_a_patch_merged;

static void Router_OnPatchDumpMergedIntoRam(void)
{
  if (router_sysex_rx_src == ROUTER_SYSEX_SRC_MATRIX_A_IN)
    router_mx_a_patch_merged = 1;

  UI_Patch_MarkRamSyncedWithDisplayedSlot(device);

  /* Intentionally switches the UI active-device selection to Matrix A: the patch data
     arrived on port A, so the LCD and all subsequent edits must reflect device A. */
  if (router_sysex_rx_src == ROUTER_SYSEX_SRC_MATRIX_A_IN)
    Show_Selected_Device(MATRIX_DEVICE_A);

  SoftPanel_DisplayHandler();

#if DEBUG_router
  Serial.println(F("GET trace: patch dump merged into Ctrlr RAM."));
#endif
}

/* Single-program / edit-buffer voice dumps: documented length is often 275 bytes, but host stacks may deliver 273–350 bytes with identical nibbled payload before F7. */
static unsigned int HandleMatrixVoiceDumpSysEx(byte *sysex, unsigned int length)
{
#if DEBUG_router
  Serial.print(F("GET trace: voice dump cmd=0x"));
  Serial.print(sysex[3], HEX);
  Serial.print(F(" len="));
  Serial.println(length, DEC);
#endif

  switch (sysex[3])
  {
    case 0x01:
      /* sysex[4]: patch slot index inside a bank dump. Transfer is paced by the synth (non-back-to-back packets;
         older notes called this EXTRATRICK — do not assume contiguous indices on a fixed timer). */
      if (MIDI_ReceivingBank) // asking bank to the Matrix "GET"
      {
        if (sysex[4] > 99)
          return sysex[4];

        Router_SetActivityLed(DOUT_F1, 1); // f1 led ON
        for (unsigned char i = 0; i < 134; ++i)
        {
          EditBuffer[device][i] = (sysex[5 + 2 * i + 1] << 4) + (sysex[5 + 2 * i] & 0x0f);
        }
        SoftPanel_ClearKeyArmOverlays();

        Write_Bank_To_BS2(device, uBank[device], sysex[4]);

        //last patch received :
        // reset receivig bank status
        // create iterative name, default apr and seq and uni and write them to mem2 & mem4
        if (sysex[4] == 99)
        {
          MIDI_ReceivingBank = false;

          lcd.setCursor(0, 1);
          lcd.print(F("Bank received !    "));
          elapsedTime = 0; //reset tmpMessage

          Write_Default_Patchname(device, uBank[device], BankNumberDump);
        }

        Router_SetActivityLed(DOUT_F1, 0);
        return sysex[4];
      }
      else // classic behaviour
      {
        Router_SetActivityLed(DOUT_SHIFT, 1); // shift led ON
        for (unsigned char i = 0; i < 134; ++i)
        {
          EditBuffer[device][i] = (sysex[5 + 2 * i + 1] << 4) + (sysex[5 + 2 * i] & 0x0f);
        }
        SoftPanel_ClearKeyArmOverlays();

        UpdateDinStates(); // update LEDs at the end of the sysex

        // print temp message on display
        //LCD_Clear();
        lcd.setCursor(0, 1);
        lcd.print(F("Patch received : "));
        LCD_PrintBCD3(sysex[4]); //lcd.print(F(" "));
        elapsedTime = 0;         //reset tmpMessage

        Router_OnPatchDumpMergedIntoRam();

        /* Core/DAW -> Ctrlr: forward to Matrix so a VST/editor 0x01 dump actually reaches the synth.
           SendEditBuffer reformats as 0x0d (edit-buffer) which is semantically equivalent for loading.
           Matrix -> Ctrlr GET: skip echo. */
        if (router_sysex_rx_src == ROUTER_SYSEX_SRC_CORE_IN)
          SendEditBuffer(device, INTERFACE_SERIAL);

        if (MIDI_PatchReceiveMode == MIDI_PATCH_RX_STORE)
        {
          Write_Bank_To_BS(device, uBank[device], sysex[4]); // write received patch without setting its number bankpatch in internal EEPROM !
        }
        // Arduino Wire.h was not fast enough for this function in v0.96: introduced a 300ms delay during upload
        // fixed in 1.00c with MINIBUFFER 128 and delay(1). improved again with extra trick in 1.02

#if (DEBUG_sysexhandler)
        Serial.print(F("sysex[4]=patch num : "));
        Serial.println(sysex[4], DEC);
        for (unsigned int i = 0; i < length; ++i)
        {
          Serial.print(sysex[i], HEX);
          Serial.print(F(" "));
        }
        Serial.println(F(" "));

        Serial.println(F("EditBuffer[device] : "));
        for (unsigned char i = 0; i < 134; ++i)
        {
          Serial.print(EditBuffer[device][i], HEX);
          Serial.print(F(" "));
        }
        Serial.println();
        Serial.println();

        Serial.print(F("END_MIDI_HandleBank "));
        Serial.println(sysex[4], DEC);
        Serial.println();
        Serial.println();
#endif

#if DEBUG_factory
        Serial.print(F("{"));
        for (unsigned char i = 0; i < 133; ++i)
        {
          Serial.print(F("0x"));
          if (EditBuffer[device][i] < 0x10)
            Serial.print(F("0"));
          Serial.print(EditBuffer[device][i], HEX);
          Serial.print(F(", "));
        }
        Serial.print(F("0x"));
        if (EditBuffer[device][133] < 0x10)
          Serial.print(F("0"));
        Serial.print(EditBuffer[device][133], HEX);
        Serial.print(F("},"));
        Serial.print(F(" // patch "));
        Serial.println(sysex[4], DEC);
#endif
        MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
        Router_SetActivityLed(DOUT_SHIFT, 0); // shift led Off
        return sysex[4];
      }

    case 0x0d:                        //EditBuffer[device]
      Router_SetActivityLed(DOUT_EDIT, 1); // Shift LED ON

      // update EditBuffer[device]
      for (unsigned char i = 0; i < 134; ++i)
      {
        EditBuffer[device][i] = (sysex[5 + 2 * i + 1] << 4) + (sysex[5 + 2 * i] & 0x0f);
      }
      SoftPanel_ClearKeyArmOverlays();
      UpdateDinStates();

      // print temp message on display
      lcd.setCursor(0, 1);
      lcd.print(F("EditBuffer received "));
      elapsedTime = 0; //reset tmpMessage

      Router_OnPatchDumpMergedIntoRam();

      /* Core/DAW -> Ctrlr: push RAM buffer to Matrix. Matrix -> Ctrlr GET: skip echo. */
      if (router_sysex_rx_src == ROUTER_SYSEX_SRC_CORE_IN)
        SendEditBuffer(device, INTERFACE_SERIAL);
      Router_SetActivityLed(DOUT_EDIT, 0); // Shift LED Off

#if DEBUG_sysexhandler
      Serial.println(F("EditBuffer[device] sysex msg type (received from DAW) !"));
      Serial.println(F("EditBuffer[device] sent to Mx : "));
      for (unsigned char i = 0; i < 134; ++i)
      {
        Serial.print(EditBuffer[device][i], HEX);
        Serial.print(F(" "));
      }
      Serial.println();
#endif

      MIDI_SetPatchReceiveMode(MIDI_PATCH_RX_STORE);
      return 1;

    default:
      return sysex[4];
  }
}

///////////////////////////////////////////////////////////
// Globales variables
///////////////////////////////////////////////////////////
//extern byte mClock; // clock tick
byte seqTriggerKeyNote = 255; // key pushed while Seq played
byte aSplit; // split note A/B = C4 (3rd octave on Matrix 6 keyboard)
static unsigned char routerSplitZoneMode;
static bool cc64PedalHeldForSeqLatch;

/* SEQ keyboard zone (split modes only). AxS (FULL_KEYBED): whole board; ARP xor SEQ enforced in ui_arp.ino. */
static bool Router_IsPitchInSeqZone(byte pitch)
{
  if (routerSplitZoneMode == ROUTER_SPLIT_FULL_KEYBED)
    return true;
  if (routerSplitZoneMode == ROUTER_SPLIT_ARP_ABOVE_SPLIT)
    return (pitch <= aSplit);
  return (pitch > aSplit);
}

///////////////////////////////////////////////////////////
// routing midi note off msg
///////////////////////////////////////////////////////////
void HandleNoteOff(byte channel, byte pitch, byte velocity)
{
  if (inTest && booting)
  {
    Serial.println(F("Note Off"));

    lcd.setCursor(18, 0);
    lcd.write(254);

    return;
  }

  MIDI_Incoming = true; // show that we receive midi message

  // playing ChordMemorised:
  if (channel == MIDI_CHANNEL && learningChord == false && currentChords != 0) {
    PLAY_CHORD( pitch, velocity, channel, currentChords, OFF); //play the chord off
    return;
  }
  
  // chords memory
  if (channel == MIDI_CHANNEL && learningChord == true) {
    LEARN_CHORD(pitch, velocity, channel, currentChords, 0); // stop feeding the chord memo array (see chords.ino) at the first note released
    learningChord = false; // stop learning midi chords
    UI_Display_Arp(); // update display
  }



  // MIDI THRU in software : MIDI IN A -> MIDI OUT CORE
  if (softMIDITHRU) {
    if (channel == MIDI_CHANNEL)
      MIDI3.sendNoteOff(pitch, velocity, channel + 4);
  }

  // sending notes off to synths
  if (channel == MIDI_CHANNEL)
  {
    // update split point: done in NoteOn
    routerSplitZoneMode = ui_SetAB;
    aSplit = ui_aSplit;

    if (routerSplitZoneMode == ROUTER_SPLIT_FULL_KEYBED)
    {
      if (ui_seqPlay && seqTriggerKeyHeld && (pitch != seqTriggerKeyNote))
        return;

      if (ui_aHold && arpRoutingEnabled)
        ARP_CaptureLatchNoteOff(pitch, velocity, channel);
      else
        MatrixDevice_SendNoteOff(device, pitch, velocity, channel);

      if (ui_seqRec || ui_seqPlay)
      {
        if (ui_seqRec)
          MatrixDevice_SendNoteOff(device, pitch, velocity, channel);

        if (ui_seqPlay && seqTriggerKeyHeld && (pitch == seqTriggerKeyNote))
        {
          if (ui_seqLatch)
          {
            seqTriggerKeyHeld = false;
            seqTriggerKeyNote = 255;
            return;
          }
          seqTriggerActive = false;
          SEQ_SetTriggerFromKeyEvent(pitch, velocity, channel, false);
          seqTriggerKeyNote = 255;
        }

        if (ui_seqPlay && seqTriggerKeyHeld && (pitch != seqTriggerKeyNote))
          return;
        return;
      }

      if (arpRoutingEnabled)
      {
        ARP_UpdateNoteStack(pitch, velocity, channel, 0);
        ARP_UpdateTriggerState(pitch, velocity, channel, 0);
#if DEBUG_ARP
        Serial.println(F("ArpegiateOption false"));
#endif
      }
      return;
    }

    /* SEQ trigger is monophonic inside SEQ zone only; notes outside SEQ zone must keep playing. */
    if (ui_seqPlay && seqTriggerKeyHeld && (pitch != seqTriggerKeyNote) && Router_IsPitchInSeqZone(pitch))
      return;

    // holds notesOff or pass thru:
    // if (ui_aHold) // previous version
    if (ui_aHold && (routerSplitZoneMode == ROUTER_SPLIT_ARP_ABOVE_SPLIT) && (pitch > aSplit))
      ARP_CaptureLatchNoteOff(pitch, velocity, channel);
    else if (ui_aHold && (routerSplitZoneMode == ROUTER_SPLIT_ARP_BELOW_SPLIT) && (pitch < aSplit))
      ARP_CaptureLatchNoteOff(pitch, velocity, channel);
    else                                           //   if(1)// ((arpNoteCount >= 7-1)||(arpNoteCount==0))
      MatrixDevice_SendNoteOff(device, pitch, velocity, channel); // let pass last noteOff after arpegio ***

    if (routerSplitZoneMode == ROUTER_SPLIT_ARP_ABOVE_SPLIT)
    {
      /* Note-off must reach ARP_UpdateNoteStack even when arpNoteCount == ARP_MAX_NOTES (stack full).
         Otherwise extra keys hold notes stuck until patch reload. */
      if ((pitch > aSplit) && arpRoutingEnabled)
      {
        // send to arp buffer
        ARP_UpdateNoteStack(pitch, velocity, channel, 0);
        //if (arpNoteCount == 0) MatrixDevice_SendNoteOff(device, pitch, velocity, channel); // kill last note
        ARP_UpdateTriggerState(pitch, velocity, channel, 0);

#if DEBUG_ARP
        Serial.println(F("ArpegiateOption false"));
#endif
      }
      else if ((pitch <= aSplit) && (ui_seqRec || ui_seqPlay)) // SEQ
      {
        if (ui_seqRec) // if we record a seq
        {
          //don't call the seqREC() with noteOff, only noteOn are useful
          MatrixDevice_SendNoteOff(device, pitch, velocity, channel); // to listen what you rec !
        }

        if (ui_seqPlay && seqTriggerKeyHeld && (pitch == seqTriggerKeyNote)) // if we play a seq and release the NoteOn key used to trigger sequence // WORKS REALLY WELL! :)
        {
          // play notesOff from the sequence following midi clock and gate time and pattern and speed :
          // TO DO : it' done in SEQ() of seq.ino
          if (ui_seqLatch)
          {
            seqTriggerKeyHeld = false;
            seqTriggerKeyNote = 255;
            return;
          }
          else
          {
            seqTriggerActive = false; // stop trigging the sequence
            // send last note off of when we stopped the sequence : that must be done here
            // sends parameters to the Seq.ino
            SEQ_SetTriggerFromKeyEvent(pitch, velocity, channel, false);
            // reset the event step count of Sequence : can be an option
            // reset trigger key note:
            seqTriggerKeyNote = 255;
          }
        }

        if (ui_seqPlay && seqTriggerKeyHeld && (pitch != seqTriggerKeyNote)) // sequencer trigger is monophonic: ignore other held keys
          return;

#if DEBUG_ARP
        Serial.println(F("arpegiateOption FALSE"));
#endif
      }
      else // normal behaviour : play notes thru
        //MatrixDevice_SendNoteOff(device, pitch, velocity, channel); // ***
        return;
    }
    else
    {
      /* Same as split-above branch: dequeue note-offs even when chord stack is full. */
      if ((pitch <= aSplit) && (arpRoutingEnabled))
      {
        // send to arp buffer
        ARP_UpdateNoteStack(pitch, velocity, channel, 0);
        //if (arpNoteCount == 0) MatrixDevice_SendNoteOff(device, pitch, velocity, channel); // kill last note
        ARP_UpdateTriggerState(pitch, velocity, channel, 0);

#if DEBUG_ARP
        Serial.println(F("ArpegiateOption false"));
#endif
      }
      else if ((pitch > aSplit) && (ui_seqRec || ui_seqPlay)) // SEQ
      {
        if (ui_seqRec) // if we record a seq
        {
          //don't call the seqREC() with noteOff, only noteOn are useful
          MatrixDevice_SendNoteOff(device, pitch, velocity, channel); // to listen what you rec !
        }

        if (ui_seqPlay && seqTriggerKeyHeld && (pitch == seqTriggerKeyNote)) // if we play a seq and release the NoteOn key used to trigger sequence // WORKS REALLY WELL! :)
        {
          // play notesOff from the sequence following midi clock and gate time and pattern and speed :
          // TO DO : it' done in SEQ() of seq.ino
          if (ui_seqLatch)
          {
            seqTriggerKeyHeld = false;
            seqTriggerKeyNote = 255;
            return;
          }
          else
          {
            seqTriggerActive = false; // stop trigging the sequence
            // send last note off of when we stopped the sequence : that must be done here
            // sends parameters to the Seq.ino
            SEQ_SetTriggerFromKeyEvent(pitch, velocity, channel, false);
            // reset the event step count of Sequence : can be an option
            // reset trigger key note:
            seqTriggerKeyNote = 255;
          }
        }

        if (ui_seqPlay && seqTriggerKeyHeld && (pitch != seqTriggerKeyNote)) // sequencer trigger is monophonic: ignore other held keys
          return;

#if DEBUG_ARP
        Serial.println(F("arpegiateOption FALSE"));
#endif
      }
      else // normal behaviour : play notes thru
        //MatrixDevice_SendNoteOff(device, pitch, velocity, channel); // *** double noteoff in midimonitor, comment required (see *** above)
        return;
    }
  }
  if (channel == MIDI_CHANNEL + 1)
    MIDI2.sendNoteOff(pitch, velocity, channel);

#if SOFTSERIAL_ENABLED
  if (channel == MIDI_CHANNEL + 2)
    MIDI4.sendNoteOff(pitch, velocity, channel);

  if (channel == MIDI_CHANNEL + 3)
    MIDI5.sendNoteOff(pitch, velocity, channel);
#endif

#if DEBUG_router
  Serial.print(F("Note OFF handled and sent : "));
  Serial.print(channel, DEC);
  Serial.print(F(" "));
  Serial.print(pitch, DEC);
  Serial.print(F(" "));
  Serial.println(velocity, DEC);
#endif

  // external midi note trigger (e.g rimshot, note=37, channel=10)
  if (systmClock == MTRGCLK && channel == MIDI_DRUMS_CHANNEL && pitch == MIDI_TRIGGER_NOTE)
  {
    ARP_PlayFromGateEdge(true);
    SEQ_PlayFromGateEdge(true);
    DOUT_PinSet(DOUT_ACTIVITY2, false); // tempo led
  }

}

///////////////////////////////////////////////////////////
// routing midi note on msg
///////////////////////////////////////////////////////////
void HandleNoteOn(byte channel, byte pitch, byte velocity)
{
  if (inTest && booting)
  {
    // test mode
    Serial.println(F("Note On"));

    // display
    lcd.setCursor(18, 0);
    lcd.write((byte)5);

    return;
  }

  // rimshot = 37
  MIDI_Incoming = true;

  // play the chord On
  if (channel == MIDI_CHANNEL && learningChord == (false) && currentChords != 0) {
    PLAY_CHORD( pitch, velocity, channel, currentChords, ON);
    return;
  }
  
  // feed the chord memory array with notes :
  if (channel == MIDI_CHANNEL && learningChord == true) {
    LEARN_CHORD( pitch, velocity, channel, currentChords, 1);

  }

  // MIDI THRU in software : MIDI IN A -> MIDI OUT CORE
  if (softMIDITHRU) {
    if (channel == MIDI_CHANNEL)
      MIDI3.sendNoteOn(pitch, velocity, channel + 4);
  }

  // learn split pitch A/S if we are in ARP menu page4 :
  if ( ui_aSplitLearning && channel == MIDI_CHANNEL && SoftPanel.Mode == Arp && SoftPanel.Page == SOFT_PAGE4) {
    ui_aSplit = pitch; // pitch note on received learned
    UI_Display_Arp(); // update displayed value
    ui_aSplitLearning = false; // stop learning
    // notice we hear the note. if we don't want to listen it/ problem with arp[] activated, do quit using return:
    return;
  }

  // sending notes On to synths
  if (velocity == 0)
  { // This acts like a NoteOff:
    HandleNoteOff(channel, pitch, velocity);
  }
  else
  {
    if (channel == MIDI_CHANNEL)
    {
      // update split point:
      routerSplitZoneMode = ui_SetAB;
      aSplit = ui_aSplit;
      //      TrspA = ui_TrspA; // 3
      //      pitchA = pitch + ((TrspA << 2) + (TrspA << 3) - 36); // 12*x = 4*x+8*x = x<<2 + x<<3

      if (routerSplitZoneMode == ROUTER_SPLIT_FULL_KEYBED)
      {
        if (ui_seqRec || ui_seqPlay)
        {
          if (ui_seqRec)
          {
            Rec_Seq(pitch, velocity, channel, 0);
            MatrixDevice_SendNoteOn(device, pitch, velocity, channel);

#if DEBUG_SEQ
            Serial.println(F("we are in Rec_Seq() inside router"));
#endif

            return;
          }

          seqTriggerKeyNote = pitch;
          seqTriggerActive = true;
          SEQ_SetTriggerFromKeyEvent(pitch, velocity, channel, seqTriggerActive);

#if DEBUG_SEQ
          Serial.println(F("we are in SEQ_SetTriggerFromKeyEvent() inside router"));
          Serial.print(F("pitch/velo/chnl : $"));
          Serial.print(pitch, HEX);
          Serial.print(F(" "));
          Serial.print(velocity, HEX);
          Serial.print(F(" "));
          Serial.println(channel, HEX);
          Serial.println();
#endif
          return;
        }

        if (arpRoutingEnabled && (arpNoteCount < ARP_MAX_NOTES))
        {
          ARP_UpdateNoteStack(pitch, velocity, channel, 1);
          ARP_UpdateTriggerState(pitch, velocity, channel, 1);

#if DEBUG_ARP
          Serial.println(F("ArpegiateOption TRUE"));
#endif
          return;
        }

        MatrixDevice_SendNoteOn(device, pitch, velocity, channel);
        return;
      }

      if (routerSplitZoneMode == ROUTER_SPLIT_ARP_ABOVE_SPLIT)
      {
        // ARPEGIO
        if ((pitch > aSplit) && (arpRoutingEnabled) && (arpNoteCount < ARP_MAX_NOTES)) // was only 'if(active_arp)'
        {
          ARP_UpdateNoteStack(pitch, velocity, channel, 1);
          ARP_UpdateTriggerState(pitch, velocity, channel, 1);

#if DEBUG_ARP
          Serial.println(F("ArpegiateOption TRUE"));
#endif
        }
        // SEQUENCER
        else if ((pitch <= aSplit) && ((ui_seqRec == 1) || (ui_seqPlay == 1)))
        {
          if (ui_seqRec) // if we record a seq
          {
            Rec_Seq(pitch, velocity, channel, 0);       // opt = 0 for the moment TO IMPROVE
            MatrixDevice_SendNoteOn(device, pitch, velocity, channel); // to listen what you rec !

#if DEBUG_SEQ
            Serial.println(F("we are in Rec_Seq() inside router"));
#endif

            return;
          }

          /* Any new NoteOn while sequence plays steals the trigger and restarts from step 0.
             The previous trigger key's NoteOff is harmlessly ignored (pitch != seqTriggerKeyNote). */
          if (ui_seqPlay)
          {
            seqTriggerKeyNote = pitch; // key you just pushed to trigger the sequence
            seqTriggerActive = true; // trig the sequence
            SEQ_SetTriggerFromKeyEvent(pitch, velocity, channel, seqTriggerActive);

#if DEBUG_SEQ
            Serial.println(F("we are in SEQ_SetTriggerFromKeyEvent() inside router"));
            Serial.print(F("pitch/velo/chnl : $"));
            Serial.print(pitch, HEX);
            Serial.print(F(" "));
            Serial.print(velocity, HEX);
            Serial.print(F(" "));
            Serial.println(channel, HEX);
            Serial.println();
#endif
            return; // stop here and return
          }

#if DEBUG_ARP
          Serial.println(F("arpegiateOption FALSE"));
#endif
        }
        else // normal behabviour : play notes
          MatrixDevice_SendNoteOn(device, pitch, velocity, channel);

        return;
      }
      else
      {
        // ARPEGIO
        if ((pitch <= aSplit) && (arpRoutingEnabled) && (arpNoteCount < ARP_MAX_NOTES)) // was only 'if(active_arp)'
        {
          ARP_UpdateNoteStack(pitch, velocity, channel, 1);
          ARP_UpdateTriggerState(pitch, velocity, channel, 1);

#if DEBUG_ARP
          Serial.println(F("ArpegiateOption TRUE"));
#endif
        }
        // SEQUENCER
        else if ((pitch > aSplit) && ((ui_seqRec == 1) || (ui_seqPlay == 1)))
        {
          if (ui_seqRec) // if we record a seq
          {
            Rec_Seq(pitch, velocity, channel, 0);       // opt = 0 for the moment TO IMPROVE
            MatrixDevice_SendNoteOn(device, pitch, velocity, channel); // to listen what you rec !

#if DEBUG_SEQ
            Serial.println(F("we are in Rec_Seq() inside router"));
#endif
            return;
          }

          /* Any new NoteOn while sequence plays steals the trigger and restarts from step 0. */
          if (ui_seqPlay)
          {
            seqTriggerKeyNote = pitch; // key you just pushed to trigger the sequence
            seqTriggerActive = true; // trig the sequence
            SEQ_SetTriggerFromKeyEvent(pitch, velocity, channel, seqTriggerActive);

#if DEBUG_SEQ
            Serial.println(F("we are in SEQ_SetTriggerFromKeyEvent() inside router"));
            Serial.print(F("pitch/velo/chnl : $"));
            Serial.print(pitch, HEX);
            Serial.print(F(" "));
            Serial.print(velocity, HEX);
            Serial.print(F(" "));
            Serial.println(channel, HEX);
            Serial.println();
#endif
            return; // stop here and return
          }
#if DEBUG_ARP
          Serial.println(F("arpegiateOption FALSE"));
#endif
        }
        else // normal behabviour : play notes
          MatrixDevice_SendNoteOn(device, pitch, velocity, channel);
        return;
      }
    }
    if (channel == (MIDI_CHANNEL + 1))
      MIDI2.sendNoteOn(pitch, velocity, channel);

    //if(channel == (MIDI_CHANNEL+8))
    //     MIDI3.sendNoteOn(pitch,velocity,channel);

#if SOFTSERIAL_ENABLED
    if (channel == MIDI_CHANNEL + 2)
      MIDI4.sendNoteOn(pitch, velocity, channel);

    if (channel == MIDI_CHANNEL + 3)
      MIDI5.sendNoteOn(pitch, velocity, channel);
#endif
  }

#if DEBUG_router
  Serial.print(F("Note ON  handled and sent : "));
  Serial.print(channel, DEC);
  Serial.print(F(" "));
  Serial.print(pitch, DEC);
  Serial.print(F(" "));
  Serial.println(velocity, DEC);
#endif

  // external midi note trigger (e.g rimshot, note=37, channel=10)
  if (systmClock == MTRGCLK && channel == MIDI_DRUMS_CHANNEL && pitch == MIDI_TRIGGER_NOTE)
  {
    ARP_PlayFromGateEdge(false);
    SEQ_PlayFromGateEdge(false);
    DOUT_PinSet(DOUT_ACTIVITY2, true); // tempo led
  }

}

/////////////////////////////////////////////////////////////////////////
//  CC router handler
////////////////////////////////////////////////////////////////////////
static unsigned char routerBankSelectMsb[4] = {255, 255, 255, 255};

static unsigned char Router_UpdateBankSelect(unsigned char matrixDeviceForBankSelect, unsigned char controlNumber, unsigned char value)
{
  if (matrixDeviceForBankSelect > MATRIX_DEVICE_D || value > uBANK_MAX)
    return 0;

  unsigned char bankSelectDeviceIndex = matrixDeviceForBankSelect - MATRIX_DEVICE_A;
  unsigned char selectedBank = value;
  if (controlNumber == 0)
  {
    routerBankSelectMsb[bankSelectDeviceIndex] = value;
  }
  else if (routerBankSelectMsb[bankSelectDeviceIndex] != 255 && routerBankSelectMsb[bankSelectDeviceIndex] != 0)
  {
    selectedBank = routerBankSelectMsb[bankSelectDeviceIndex];
  }

  uBank[matrixDeviceForBankSelect] = selectedBank;
  return 1;
}

void HandleControlChange(byte channel, byte controlNumber, byte value)
{
  MIDI_Incoming = true;

  // Here are managed Control change messages : Control change recognized by Matrix 1000 (named as Active Controllers in operating manual) are
  // directly forwarded to the appropriate Serial port selected by the device function. Control change not recognized by Matrix 1000 but
  // generated by DAW are forwarded to the appropriate serial port regarding channel. directly recorded by a DAW.
  // Notice than the Arduino Matrix Controller does generate CC messages when sending param sysex messages for being
  // Notice that bank select (CC=00) is moreover differently managed as it commands the bank select for the Arduino Matrix Controller.
  // pseudo code :
  //  if(CC == message classiques (breath, modwheel, etc))
  //    sendControlChange(controlNumber, value, channel)
  //
  //  else
  //    MIDI_SendVoiceParam(interface,param, value, state mThru_XCc) / interface defined by channel number (1 or 2)
  // (mThru_XCc == true) if Sysex/CC enabled.

#if DEBUG_router
  Serial.print(F("ControlChange handled: "));
  Serial.print(channel, DEC);
  Serial.print(F(" "));
  Serial.print(controlNumber, DEC);
  Serial.print(F(" "));
  Serial.println(value, DEC);
#endif

  if ((channel >= MIDI_CHANNEL) && (channel <= (MIDI_CHANNEL + 3)) && (controlNumber < 128) && (value < 128))
  {
    switch (controlNumber)
    {
      case 0:           // bank select
      case 32:          // bank select LSB
      {
        unsigned char bankDevIdx = (unsigned char)(channel - MIDI_CHANNEL);
        if (bankDevIdx < 4)
        {
          unsigned char matrixDeviceForBankCc = MATRIX_DEVICE_A + bankDevIdx;
          if (Router_UpdateBankSelect(matrixDeviceForBankCc, controlNumber, value))
          {
            SoftPanel.Mode = Patch;
            if (!UI_TempMessageActive())
              SoftPanel_DisplayHandler();
            return;
          }
        }
        break;
      }

      // manage Sustain (pedal 2) when arp is running to (de)activate arpHold (15 MARS 2021)
      // MIDI CC 64 Damper Pedal /Sustain Pedal On/Off switch that controls sustain. (See also Sostenuto CC 66)
      // 0 to 63 = Off, 64 to 127 = On
      case 64:  // Sustain (pedal 2)
        if (channel == MIDI_CHANNEL)
        {
          if (arpRoutingEnabled)
          {
            if (value > 63)
              ui_aHold = true;
            else if (ui_aHold)
            {
              ARP_ReleaseLatchedNoteOffs(true);
              ui_aHold = false;
            }
          }
          else if (ui_seqPlay && !ui_seqRec)
          {
            if (value > 63)
            {
              if (!cc64PedalHeldForSeqLatch)
              {
                UI_Arp_SetSeqLatch(true);
                cc64PedalHeldForSeqLatch = true;
              }
            }
            else if (cc64PedalHeldForSeqLatch)
            {
              UI_Arp_SetSeqLatch(false);
              cc64PedalHeldForSeqLatch = false;
            }
          }
          else
          {
            if (channel == MIDI_CHANNEL + 0)
              MIDI1.sendControlChange(controlNumber, value, channel);

            if (channel == MIDI_CHANNEL + 1)
              MIDI2.sendControlChange(controlNumber, value, channel);

#if SOFTSERIAL_ENABLED
            if (channel == MIDI_CHANNEL + 2)
              MIDI4.sendControlChange(controlNumber, value, channel);

            if (channel == MIDI_CHANNEL + 3)
              MIDI5.sendControlChange(controlNumber, value, channel);
#endif
          }
        }
        break;

      case 1:   // Modwheel = LEVER2
      case 2:   // breath control = LEVER3
      case 4:   // footcontrol = PEDAL1
      case 6:   // data entry
      case 7:   // midi Volume
      //case 64:  // Sustain (pedal 2)
      case 96:  // data increment
      case 97:  // data decrement
      case 98:  // NRPN LSB
      case 99:  // NRPN MSB
      case 100: // RPN LSB
      case 101: // RPN MSB
      case 120: // all sounds off
      case 121: // (All Controllers Off)
      case 122: // local on/off
      case 123: // all notes off
      case 124: // omni off
      case 125: // omni on
      case 126: // mode mono
      case 127: // mode poly
        if (channel == MIDI_CHANNEL + 0)
          MIDI1.sendControlChange(controlNumber, value, channel);

        if (channel == MIDI_CHANNEL + 1)
          MIDI2.sendControlChange(controlNumber, value, channel);

#if SOFTSERIAL_ENABLED
        if (channel == MIDI_CHANNEL + 2)
          MIDI4.sendControlChange(controlNumber, value, channel);

        if (channel == MIDI_CHANNEL + 3)
          MIDI5.sendControlChange(controlNumber, value, channel);
#endif
        //return;
        break;

      case 94: // GliGli Unison Detune
      {
        int unison_index = (int)channel - (int)MIDI_CHANNEL;
        if (unison_index >= 0 && unison_index < 4) {
          UnisonDetune[unison_index] = value;
        }
      }
        // transmit stuff
        if (channel == MIDI_CHANNEL + 0)
          MIDI1.sendControlChange(94, value, channel);

        if (channel == MIDI_CHANNEL + 1)
          MIDI2.sendControlChange(94, value, channel);

#if SOFTSERIAL_ENABLED
        if (channel == MIDI_CHANNEL + 2)
          MIDI4.sendControlChange(94, value, channel);

        if (channel == MIDI_CHANNEL + 3)
          MIDI5.sendControlChange(94, value, channel);
#endif
        break;

      default:
        if (channel == MIDI_CHANNEL && mThru_XCc) // case A
        {
          MIDI_SendVoiceParam(INTERFACE_SERIAL1, Translate_CC_SX(controlNumber), value, false);
          update_EditBuffer(MATRIX_DEVICE_A, Translate_CC_SX(controlNumber), value);
          UpdateDinStates();
        }
        else if (channel == (MIDI_CHANNEL + 1) && mThru_XCc) // case B
        {
          MIDI_SendVoiceParam(INTERFACE_SERIAL2, Translate_CC_SX(controlNumber), value, false);
          update_EditBuffer(MATRIX_DEVICE_B, Translate_CC_SX(controlNumber), value);
          UpdateDinStates();
        }
        else if (channel == (MIDI_CHANNEL + 2) && mThru_XCc) // case C
        {
          MIDI_SendVoiceParam(INTERFACE_SERIAL4, Translate_CC_SX(controlNumber), value, false);
          update_EditBuffer(MATRIX_DEVICE_C, Translate_CC_SX(controlNumber), value);
          UpdateDinStates();
        }
        else if (channel == (MIDI_CHANNEL + 3) && mThru_XCc) // case D
        {
          MIDI_SendVoiceParam(INTERFACE_SERIAL5, Translate_CC_SX(controlNumber), value, false);
          update_EditBuffer(MATRIX_DEVICE_D, Translate_CC_SX(controlNumber), value);
          UpdateDinStates();
        }
        else
        {
          /* Core DIN mirror for DAW/controller apps (orthogonal to Matrix localControl / XCC). */
          if (coreMirrorFlags & CORE_MIRROR_INCOMING_CC)
            MIDI3.sendControlChange(controlNumber, value, channel);
        }
        // legacy code :
        //        MIDI_SendVoiceParam(channel - MIDI_CHANNEL + 1, pgm_read_word_near(&singlePatchDataFormatX[controlNumber][2]), value, false); // WORKING !!! 0.99r
        //        update_EditBuffer(device, pgm_read_word_near(&singlePatchDataFormatX[controlNumber][3]), value);
        //        //EditBuffer[device][pgm_read_word_near(&singlePatchDataFormatX[controlNumber][3])] = value; // update the edit buffer ! ^^
        //        UpdateDinStates();
        break;

#if DEBUG_router
        Serial.print(F("ControlChange MIDI_SendVoiceParam/EditBuffer[device] : "));
        Serial.print(channel, DEC);
        Serial.print(F(" "));
        Serial.print(controlNumber, DEC);
        Serial.print(F(" "));
        Serial.println(value, DEC);
        Serial.print(F("EditBuffer[device]["));
        Serial.print(controlNumber, HEX);
        Serial.print(F("] = "));
        Serial.println(value, HEX);
#endif
    }
  }
  else
  {
    // not concerned, so quit
    return;
  }
}

/////////////////////////////////////////////////////////////////////////
//  CC router handler
////////////////////////////////////////////////////////////////////////
void HandleProgramChange(byte channel, byte program)
{
  MIDI_Incoming = true;

  if ((channel >= MIDI_CHANNEL) && (channel <= MIDI_CHANNEL + 3) && (program < 100))
  {
    unsigned char deviceIndex = channel - MIDI_CHANNEL;
    device = MATRIX_DEVICE_A + deviceIndex;
    uPatch[device] = program;
    Show_Selected_Device(device);
    unsigned char mxUart = Device_MatrixUart(device);

#if DEBUG_midi
    Serial.print(F("channel = "));
    Serial.println(channel, DEC);
    Serial.print(F("program = "));
    Serial.println(program, DEC);
    Serial.print(F("device = "));
    Serial.println(channel + MATRIX_DEVICE_A - MIDI_CHANNEL, DEC);
    Serial.print(F("INTERFACE_SERIAL = "));
    Serial.println(INTERFACE_SERIAL, DEC);
    Serial.print(F("uPatch[device] = "));
    Serial.println(uPatch[device], DEC);
#endif

    if (localControl)
    {
      /* LOC ON: Ctrlr BS snapshot + SysEx snapshot to Matrix (legacy DAW/Library authority). */
      Read_Patch_From_BS(device, uBank[device], uPatch[device]);
      UI_Arp_ResetRuntime();
      ArpParameters_Load(device);
      UpdateDinStates();
      SendEditBuffer(device, mxUart);
      MIDI_Send_UNISONDETUNE(mxUart, UnisonDetune[device]);
    }
    else
    {
      /* LOC OFF: MIDI bank/program to Matrix UART, then GET to align Ctrlr RAM + naming. */
      UI_Arp_ResetRuntime();
      UpdateDinStates();
      if (!Device_MatrixIs6(device))
        MIDI_SetBank(mxUart, uBank[device]);
      MIDI_SendPatchProgram(mxUart, program);
      UI_Patch_InvalidateRamSlotSync(device);
      MIDI_RequestCurrentEditBuffer(device, mxUart);
      ArpParameters_Load(device);
    }

    SoftPanel.Mode = Patch;
    if (!UI_TempMessageActive())
      SoftPanel_DisplayHandler();
    return;
  }

  return;
}

/////////////////////////////////////////////////////////////////////////
//  aftertouch router handler
////////////////////////////////////////////////////////////////////////
void HandleAfterTouchChannel(byte channel, byte pressure)
{
  MIDI_Incoming = true;

  if (channel == MIDI_CHANNEL + 0)
    MIDI1.sendAfterTouch(pressure, channel);

  if (channel == MIDI_CHANNEL + 1)
    MIDI2.sendAfterTouch(pressure, channel);

  //if(channel == MIDI_CHANNEL+8)
  //     MIDI3.sendAfterTouch(pressure, channel);

#if SOFTSERIAL_ENABLED
  if (channel == MIDI_CHANNEL + 2)
    MIDI4.sendAfterTouch(pressure, channel);

  if (channel == MIDI_CHANNEL + 3)
    MIDI5.sendAfterTouch(pressure, channel);
#endif

#if DEBUG_router
  Serial.print(F("Aftertouch handled and sent : "));
  Serial.print(channel, DEC);
  Serial.print(F(" aftertouch "));
  Serial.println(pressure);
#endif
}

/////////////////////////////////////////////////////////////////////////
//  pitchbend router handler
////////////////////////////////////////////////////////////////////////
void HandlePitchBend(byte channel, int bend)
{
  MIDI_Incoming = true;

  // this glitches :/
  if (channel == MIDI_CHANNEL + 0)
    MIDI1.sendPitchBend(bend, channel);

  if (channel == MIDI_CHANNEL + 1)
    MIDI2.sendPitchBend(bend, channel);

  //if(channel == MIDI_CHANNEL+8)
  //     MIDI3.sendPitchBend(bend, channel);

#if SOFTSERIAL_ENABLED
  if (channel == MIDI_CHANNEL + 2)
    MIDI4.sendPitchBend(bend, channel);

  if (channel == MIDI_CHANNEL + 3)
    MIDI5.sendPitchBend(bend, channel);
#endif

#if DEBUG_router
  Serial.print(F("Pitchbend handled and sent : "));
  Serial.print(channel, DEC);
  Serial.print(F(" pitchbend = "));
  Serial.println(bend, DEC);
#endif
}

/////////////////////////////////////////////////////////////////////////
//  F8 clock router handler
////////////////////////////////////////////////////////////////////////
void HandleClock(void)
{
  // don't show midi here : the heartbeat LED does
  // MIDI_Incoming = true;

  if (systmClock == MIDCLK)
  {
    ARP_PlayFromClockTick(); // clock-driven arpeggiator path

    SEQ_PlayFromClockTick(); // clock-driven sequencer path

    // each time a clock message 0xf8 is received on MIDI3 Input port we increment mClock :
    ++mClock;
    if (mClock > 23) // 24 ppqn
      mClock = 0;    // reset

  // Flash on each beat during a half quarter (metronome): 6 pulses x 4 = 24 ppqn
    // ||  0  1  2  3  4  5 |  6  7  8  9 10 11 | 12 13 14 15 16 17 | 18 19 20 21 22 23 ||  //
    if (mClock > 5)
      DOUT_PinSet(DOUT_ACTIVITY2, 0); // heartbeat led
    else
      DOUT_PinSet(DOUT_ACTIVITY2, 1);
  }
#if DEBUG_router
  Serial.print(F("midi Clock handled. "));
  Serial.print(F("mClock = "));
  Serial.println(mClock);
#endif
}

/////////////////////////////////////////////////////////////////////////
//  FA start router handler
////////////////////////////////////////////////////////////////////////
void HandleStart(void)
{
  MIDI_Incoming = true;
  if (systmClock == MIDCLK)
  {
    mClock = -1; // reset bar (= 255)
  }
#if DEBUG_router
  Serial.print(F("midi Start handled. "));
  Serial.print(F("mClock = "));
  Serial.println(mClock);
  Serial.println();
#endif
}

/////////////////////////////////////////////////////////////////////////
//  FC stop router handler
////////////////////////////////////////////////////////////////////////
void HandleStop(void)
{
  MIDI_Incoming = true;
  if (systmClock == MIDCLK)
  {
    mClock = 24;              // end bar
    DOUT_PinSet(DOUT_ARP, 0); // light off Arp LED
  }
#if DEBUG_router
  Serial.print(F("midi Stop handled. "));
  Serial.print(F("mClock = "));
  Serial.println(mClock);
  Serial.println();
#endif
}
/////////////////////////////////////////////////////////////////////////
//  FB continue router handler
////////////////////////////////////////////////////////////////////////
void HandleContinue(void)
{
  MIDI_Incoming = true;

  // ... what to do :/ ??? nop

#if DEBUG_router
  Serial.print(F("midi Continue handled. "));
  Serial.print(F("mClock = "));
  Serial.println(mClock);
  Serial.println();
#endif
}

static void Router_SetActivityLed(unsigned char pin, unsigned char state)
{
  unsigned char previous_layer = LED_GetWriteLayer();
  LED_SetWriteLayer(LED_LAYER_ACTIVITY);
  DOUT_PinSet(pin, state);
  LED_SetWriteLayer(previous_layer);
}

/* Core DIN (Serial1 / MIDI3): use selected `device` for patch routing.
   Related MIDI-library SysEx / throughput discussion:
   https://forum.arduino.cc/index.php?topic=344674.0 */
void HandleSysEx_CoreIn(byte *sysex, unsigned int length)
{
#if DEBUG_sysexhandler
  Serial.println(millis());
#endif

  Router_SetActivityLed(DOUT_ACTIVITY, 1); // midi led ON

#if DEBUG_sysexhandler
  Serial.println(F("HandleSysEx_CoreIn : "));
  for (unsigned int i = 0; i < length; ++i)
  {
    Serial.print(sysex[i], HEX);
    Serial.print(F(" "));
  }
  Serial.println(F("EOX "));
  Serial.print(F("length = "));
  Serial.println(length, DEC);
  Serial.println();
#endif

  router_sysex_rx_src = ROUTER_SYSEX_SRC_CORE_IN;
  /* Parse without disabling MIDI callbacks or flushing Serial — legacy attempts were unnecessary (NRT path stable since ~2016). */
  HandleReceivedSysEx(sysex, length);

  Router_SetActivityLed(DOUT_ACTIVITY, 0); // midi led Off
}

/*
  Matrix port A DIN (Serial3 / MIDI1): incoming patch dumps always belong to
  MATRIX_DEVICE_A hardware path; do not rely on UI `device` (may point elsewhere).
*/
void HandleSysEx_MatrixA_In(byte *sysex, unsigned int length)
{
  /* Primary defence: SERIAL_RX_BUFFER_SIZE 256 prevents most UART overflow.
     Secondary defence: reassemble across callbacks in case a main-loop stall
     still causes the 275-byte dump to be split into two or more chunks. */
  static byte   matrix_a_buf[351]; // = SysExMaxSize; shared with Matrix1000Settings
  static unsigned int matrix_a_len = 0;

#if DEBUG_router
  Serial.print(F("GET trace: MatrixA callback len="));
  Serial.println(length, DEC);
#endif

#if DEBUG_sysexhandler
  Serial.println(millis());
  Serial.println(F("HandleSysEx_MatrixA_In : "));
  for (unsigned int i = 0; i < length; ++i)
  {
    Serial.print(sysex[i], HEX);
    Serial.print(F(" "));
  }
  Serial.println(F("EOX "));
  Serial.print(F("length = "));
  Serial.println(length, DEC);
  Serial.println();
#endif

  Router_SetActivityLed(DOUT_ACTIVITY, 1);

  /* New F0 → start fresh accumulation regardless of any prior partial state. */
  if (length > 0 && sysex[0] == 0xF0)
    matrix_a_len = 0;

  /* Append bytes to local buffer, guarding against overflow. */
  for (unsigned int i = 0; i < length; ++i)
  {
    if (matrix_a_len < sizeof(matrix_a_buf))
      matrix_a_buf[matrix_a_len++] = sysex[i];
  }

  /* Process only when a complete F0…F7 frame has been accumulated. */
  if (matrix_a_len < 2
      || matrix_a_buf[0] != 0xF0
      || matrix_a_buf[matrix_a_len - 1] != 0xF7)
  {
    Router_SetActivityLed(DOUT_ACTIVITY, 0);
    return;
  }

  unsigned char saved_dev   = device;
  unsigned char saved_iface = INTERFACE_SERIAL;
  bool          saved_mod   = matrix_modele;

  device           = MATRIX_DEVICE_A;
  INTERFACE_SERIAL = INTERFACE_SERIAL1;
  matrix_modele    = matrix_model_A;

  router_mx_a_patch_merged = 0;
  router_sysex_rx_src      = ROUTER_SYSEX_SRC_MATRIX_A_IN;
  HandleReceivedSysEx(matrix_a_buf, matrix_a_len);

  /* Patch merged into EditBuffer[A]: keep UI/device pinned to Matrix A. */
  if (!router_mx_a_patch_merged)
  {
    device           = saved_dev;
    INTERFACE_SERIAL = saved_iface;
    matrix_modele    = saved_mod;
  }
  router_mx_a_patch_merged = 0;
  matrix_a_len = 0; // ready for next message

  Router_SetActivityLed(DOUT_ACTIVITY, 0);
}

///////////////////////////////////////////////////////
// received SysEx handler
////////////////////////////////////////////////////////
unsigned int HandleReceivedSysEx(byte *sysex, unsigned int length)
{
  if (length < 4)
    return 0;

  if ((sysex[1] == 0x10) && (sysex[2] == 0x06)) // for matrix synths and Matrix Ctrlr units
  {
    /* Voice / single-patch dumps: docs cite 275 B; some stacks report full SysExMaxSize.
       Accept 273..351 and route by command byte (0x01/0x0d) rather than trailing-byte position. */
    if (length >= 273 && length <= 351 && sysex[0] == 0xf0
        && (sysex[3] == 0x01 || sysex[3] == 0x0d))
    {
      return HandleMatrixVoiceDumpSysEx(sysex, length);
    }

    switch (length)
    {
      case 7:
        // MIDI_RequestMastersParameters
        if (sysex[3] == 0x04 && sysex[4] == 0x03)
        {
          // requete sur Ctrlr + envoi Core out
          SendGlobalParameters(INTERFACE_SERIAL3);
        }

        // MIDI_RequestEditBuffer
        if (sysex[3] == 0x04 && sysex[4] == 0x04)
        {
          // requete sur Ctrlr + envoi core out
          SendEditBuffer( device, INTERFACE_SERIAL3);
        }
        // parameter sysex
        if (sysex[3] == 0x06)
        {
          // get parameter and its value -> sysex[4] & sysex[5]
          // update editbuffer & UI (dout) of the selected device,
          update_EditBuffer(device, sysex[4], sysex[5]);
          UpdateDinStates();
          // send parameter's value to the selected device
          MIDI_SendVoiceParam(INTERFACE_SERIAL, sysex[4], sysex[5], mThru_XCc);
        }
        return sysex[3];
        break;

      case 351:
        if ((sysex[3] == 0x03) && (sysex[4] == 0x03))
        {
          Router_SetActivityLed(DOUT_SHIFT, 1); // shift led ON
          Router_SetActivityLed(DOUT_CFG, 1);
          //SR.Led_Pin_Write(DOUT_MATRIXMOD, 1);
          for (unsigned char i = 0; i < GLOBALPARAMETERS_SIZE; ++i)
          {
            // define buffer
            GlobalParameters[i] = (sysex[5 + 2 * i + 1] << 4) + (sysex[5 + 2 * i] & 0x0f);
            // write master parameters in internal EEPROM here :
            EEPROM.update(EEPROM_GLOBALPARAMETERS + i, GlobalParameters[i]);

#if DEBUG_inteeprom
            Serial.print(F("writing GlobalParameter["));
            Serial.print(i, DEC);
            Serial.print(F("] on internal EEPROM addr : $"));
            Serial.println(EEPROM_GLOBALPARAMETERS + i, HEX);
#endif
          }

#if DEBUG_sysexhandler
          Serial.println(F("Master Parameters[ ] = { "));
          for (unsigned char i = 0; i < GLOBALPARAMETERS_SIZE; ++i)
          {
            Serial.print(GlobalParameters[i], DEC);
            Serial.print(F(", ")); // to get it via serial debug and put into arduino IDE code easily ;)
          }
          Serial.println(F(" }"));
#endif
          // print temp message on display
          LCD_Clear();
          lcd.setCursor(0, 1);
          lcd.print(F("Master received     "));
          elapsedTime = 0; //reset tmpMessage

          Router_SetActivityLed(DOUT_SHIFT, 0); // shift led Off
          Router_SetActivityLed(DOUT_CFG, 0);
          //SR.Led_Pin_Write(DOUT_ARP, 0);

          return 3; // code3 = master parameters sysex
        }
        else
          return 350;

        break;

      case 6:
        if (sysex[3] == 0x0a)
        {
          uBank[device] = sysex[4];
          return 0x0a;
        }
        else
          return sysex[3];
        break;

      case 143:
        if (sysex[3] == 0x09) // arp sysex
        {
          Router_SetActivityLed(DOUT_ARP, 1); // arp led ON
          Router_SetActivityLed(DOUT_EDIT, 1);
          // get arrays
          for (unsigned char i = 0; i < 20; ++i)
          {
            ArpParametersOrig[i] = (sysex[5 + 2 * i + 1] << 4) + (sysex[5 + 2 * i] & 0x0f);
          }
          for (unsigned char j = 0; j < 32; j++)
          {
            sequenceOrig[j][0] = (sysex[46 + (2 * j)] << 4) + (sysex[45 + (2 * j)] & 0x0f);
          }
          for (unsigned char k = 0; k < 32; k++)
          {
            sequenceOrig[k][1] = (sysex[78 + (2 * k)] << 4) + (sysex[77 + (2 * k)] & 0x0f);
          }
          //saving is done by the Bank dump,
          //so upload arpsysex BEFORE PatchData

          Router_SetActivityLed(DOUT_ARP, 0); // arp led ON
          Router_SetActivityLed(DOUT_EDIT, 0);
          return 0x09;
        }
        else
          return sysex[3];
        break;

      case 9:
        if (sysex[3] == 0x08) // Unison sysex
        {
          Router_SetActivityLed(DOUT_EDIT, 1);
          UnisonDetuneOrig = (sysex[6] << 4) + (sysex[5] & 0x0f);
          //saving is done by the Bank dump,
          //so upload Unisonsysex BEFORE PatchData
          Router_SetActivityLed(DOUT_EDIT, 0);
          return 6;
        }
        else
          return sysex[3];
        break;

      case 52:                // SystemCfg
        if (sysex[3] == 0x0f) // // SystemCfg
        {
          Router_SetActivityLed(DOUT_CFG, 1);

          // Clamp received values before persisting to avoid invalid runtime/EEPROM state.
          unsigned char rx_midi_channel = sysex[4];
          if (rx_midi_channel < 1 || rx_midi_channel > 16) rx_midi_channel = 1;

          unsigned char rx_filter_sustain_mode = sysex[5];
          if (rx_filter_sustain_mode > FILTER_ENV_MODE_HACKED) rx_filter_sustain_mode = FILTER_ENV_MODE_HACKED;

          unsigned char rx_bank_a = sysex[6];
          unsigned char rx_patch_a = sysex[7];
          unsigned char rx_bank_b = sysex[8];
          unsigned char rx_patch_b = sysex[9];
          unsigned char rx_bank_c = sysex[10];
          unsigned char rx_patch_c = sysex[11];
          unsigned char rx_bank_d = sysex[12];
          unsigned char rx_patch_d = sysex[13];
          if (rx_bank_a > uBANK_MAX) rx_bank_a = uBANK_MAX;
          if (rx_patch_a > uPATCH_MAX) rx_patch_a = uPATCH_MAX;
          if (rx_bank_b > uBANK_MAX) rx_bank_b = uBANK_MAX;
          if (rx_patch_b > uPATCH_MAX) rx_patch_b = uPATCH_MAX;
          if (rx_bank_c > uBANK_MAX) rx_bank_c = uBANK_MAX;
          if (rx_patch_c > uPATCH_MAX) rx_patch_c = uPATCH_MAX;
          if (rx_bank_d > uBANK_MAX) rx_bank_d = uBANK_MAX;
          if (rx_patch_d > uPATCH_MAX) rx_patch_d = uPATCH_MAX;

          unsigned char rx_device = sysex[14];
          if (rx_device > MATRIX_DEVICE_D) rx_device = MATRIX_DEVICE_A;

          unsigned char rx_model_a = sysex[15] ? 1 : 0;
          unsigned char rx_model_b = sysex[16] ? 1 : 0;
          unsigned char rx_model_c = sysex[17] ? 1 : 0;
          unsigned char rx_model_d = sysex[18] ? 1 : 0;
          unsigned char rx_encoder_inverted = sysex[19] ? 1 : 0;
          unsigned char rx_mthru_xcc = sysex[20] ? 1 : 0;

          unsigned char rx_zone[4][5];
          for (unsigned char i = 0; i < 4; ++i)
          {
            for (unsigned char j = 0; j < 5; ++j)
            {
              rx_zone[i][j] = sysex[22 + 5 * i + j];
            }
            if (rx_zone[i][0] < 1 || rx_zone[i][0] > 16) rx_zone[i][0] = ZONE[i][0];
            if (rx_zone[i][1] > 127) rx_zone[i][1] = ZONE[i][1];
            if (rx_zone[i][2] > 5) rx_zone[i][2] = ZONE[i][2];
            if (rx_zone[i][3] > 127) rx_zone[i][3] = ZONE[i][3];
            if (rx_zone[i][4] < 1 || rx_zone[i][4] > 16) rx_zone[i][4] = ZONE[i][4];
          }

          unsigned char rx_z_active = sysex[42] ? 1 : 0;
          unsigned char rx_local_control = sysex[43] ? 1 : 0;
          unsigned char rx_core_mirror_flags = (CORE_MIRROR_INCOMING_CC | CORE_MIRROR_PATCH_NAV);
          if (sysex[45] == CORE_MIRROR_EEPROM_MARKER)
            rx_core_mirror_flags = sysex[44] & (CORE_MIRROR_INCOMING_CC | CORE_MIRROR_PATCH_NAV);

          // update system cfg parameters in RAM
          MIDI_CHANNEL = rx_midi_channel;
          FilterSustainMode = rx_filter_sustain_mode;
          uBank[MATRIX_DEVICE_A] = rx_bank_a;
          uPatch[MATRIX_DEVICE_A] = rx_patch_a;
          uBank[MATRIX_DEVICE_B] = rx_bank_b;
          uPatch[MATRIX_DEVICE_B] = rx_patch_b;
          uBank[MATRIX_DEVICE_C] = rx_bank_c;
          uPatch[MATRIX_DEVICE_C] = rx_patch_c;
          uBank[MATRIX_DEVICE_D] = rx_bank_d;
          uPatch[MATRIX_DEVICE_D] = rx_patch_d;
          device = rx_device;
          matrix_model_A = rx_model_a;
          matrix_model_B = rx_model_b;
          matrix_model_C = rx_model_c;
          matrix_model_D = rx_model_d;
          encoder_inverted = rx_encoder_inverted;
          mThru_XCc = rx_mthru_xcc;
          // dummy sysex[21] EEPROM.read(EEPROM_EXTCLOCK) -> not used
          for (unsigned char i = 0; i < 4; ++i)
          {
            for (unsigned char j = 0; j < 5; ++j)
            {
              ZONE[i][j] = rx_zone[i][j];
            }
          }
          zActive = rx_z_active;
          localControl = rx_local_control;
          coreMirrorFlags = rx_core_mirror_flags;

#if DEBUG_sysexhandler
          Serial.println(F("SystemCfg msg received "));
          for (unsigned char i = 0; i < 52; ++i)
          {
            Serial.print(sysex[i], HEX);
            Serial.print(F(" ")); // to get it via serial debug and put into code easily ;)
          }
          Serial.println();
#endif

          // print temp message on display
          lcd.setCursor(0, 1);
          lcd.print(F("System received    "));
          elapsedTime = 0; //reset tmpMessage

          // http://www.locoduino.org/spip.php?article72

          // update system cfg parameters in ROM
          EEPROM.update(EEPROM_MIDI_CHANNEL, MIDI_CHANNEL);
          EEPROM.update(EEPROM_FILTERSUSTAIN_MODE, FilterSustainMode); // save this
          EEPROM.update(EEPROM_LASTBANKA, uBank[MATRIX_DEVICE_A]);
          EEPROM.update(EEPROM_LASTPATCHA, uPatch[MATRIX_DEVICE_A]);
          EEPROM.update(EEPROM_LASTBANKB, uBank[MATRIX_DEVICE_B]);
          EEPROM.update(EEPROM_LASTPATCHB, uPatch[MATRIX_DEVICE_B]);
          EEPROM.update(EEPROM_LASTBANKC, uBank[MATRIX_DEVICE_C]);
          EEPROM.update(EEPROM_LASTPATCHC, uPatch[MATRIX_DEVICE_C]);
          EEPROM.update(EEPROM_LASTBANKD, uBank[MATRIX_DEVICE_D]);
          EEPROM.update(EEPROM_LASTPATCHD, uPatch[MATRIX_DEVICE_D]);
          EEPROM.update(EEPROM_DEVICE, device); // save last device used (note : don't use too much write eeprom)
          EEPROM.update(EEPROM_MATRIX_MODELE_A, matrix_model_A);
          EEPROM.update(EEPROM_MATRIX_MODELE_B, matrix_model_B);
          EEPROM.update(EEPROM_MATRIX_MODELE_C, matrix_model_C);
          EEPROM.update(EEPROM_MATRIX_MODELE_D, matrix_model_D);
          EEPROM.update(EEPROM_ENCODER_INVERTED, encoder_inverted);
          EEPROM.update(EEPROM_MTHRU_XCC, mThru_XCc);
          ZONE_Save();
          EEPROM.update(EEPROM_LOCAL_CONTROL, localControl);
          EEPROM.update(EEPROM_CORE_MIRROR, coreMirrorFlags);
          EEPROM.update(EEPROM_CORE_MIRROR_MARKER, CORE_MIRROR_EEPROM_MARKER);

#if DEBUG_inteeprom
          Serial.print(F("writing SystemCfg, "));
          Serial.print(F("sysex type $"));
          Serial.println(sysex[3], HEX);

#endif

          // reboot system
          software_Reboot();

          return 52;
        }
        else
          return sysex[3];
        break;

      case 8: // diagnostics: F0 10 06 0F <sub> <p1> <p2> F7 — length 8 (sysex[4] subcommand, not sysex[3])
        if (sysex[3] != 0x0f)
          return sysex[4];
        if (sysex[4] == 0x01) // echo on core out only
        {
          MIDI_Rcv_Diagnostics(INTERFACE_SERIAL3, sysex[5], sysex[6]);
          return 8;
        }
        if (sysex[4] == 0x02) // echo on all Matrix Ctrlr MIDI outputs
        {
          MIDI_Rcv_Diagnostics(INTERFACE_SERIAL3, sysex[5], sysex[6]);
          MIDI_Rcv_Diagnostics(INTERFACE_SERIAL1, sysex[5], sysex[6]);
          MIDI_Rcv_Diagnostics(INTERFACE_SERIAL2, sysex[5], sysex[6]);
          MIDI_Rcv_Diagnostics(INTERFACE_SERIAL4, sysex[5], sysex[6]);
          MIDI_Rcv_Diagnostics(INTERFACE_SERIAL5, sysex[5], sysex[6]);
          return 8;
        }
        return sysex[4];
        break;

      default:
        return 0x10;
        break;
    }
  }
  else
  {
    // not matrix, it is something else, so return.
    return 0;
  }
#if DEBUG_sysexhandler
  Serial.println(F("END of MIDI_HandleBank() "));
#endif
}

///////////////////////////////////////////////////////////////////////////////////
// Activate all necessary MIDI callbacks
// Connect the midi callbacks to the library
///////////////////////////////////////////////////////////////////////////////////
void enableMidiCallbacks(void)
{
  /////// Midi CORE IN //////////////////
  MIDI3.setHandleNoteOff(ZoneNoteOff);
  MIDI3.setHandleNoteOn(ZoneNoteOn);
  MIDI3.setHandleControlChange(ZoneControlChange);
  MIDI3.setHandleProgramChange(HandleProgramChange);
  MIDI3.setHandleAfterTouchChannel(ZoneAfterTouchChannel);
  MIDI3.setHandlePitchBend(ZonePitchBend);
  MIDI3.setHandleSystemExclusive(HandleSysEx_CoreIn);
  MIDI3.setHandleClock(HandleClock);
  MIDI3.setHandleStart(HandleStart);
  MIDI3.setHandleContinue(HandleContinue);
  MIDI3.setHandleStop(HandleStop);

  /////// Midi IN A /////////////////////
  MIDI1.setHandleNoteOff(ZoneNoteOff);
  MIDI1.setHandleNoteOn(ZoneNoteOn);
  MIDI1.setHandleControlChange(ZoneControlChange);
  MIDI1.setHandleProgramChange(HandleProgramChange);
  MIDI1.setHandleAfterTouchChannel(ZoneAfterTouchChannel);
  MIDI1.setHandlePitchBend(ZonePitchBend);
  MIDI1.setHandleSystemExclusive(HandleSysEx_MatrixA_In);
}

////////////////////////////////////////////////////////////////////////////////////
// Deactivate all activated MIDI callbacks
////////////////////////////////////////////////////////////////////////////////////
void disableMidiCallbacks(void)
{
  /////// Midi CORE IN //////////////////
  MIDI3.disconnectCallbackFromType(midi::NoteOn);
  MIDI3.disconnectCallbackFromType(midi::NoteOff);
  MIDI3.disconnectCallbackFromType(midi::ControlChange);
  MIDI3.disconnectCallbackFromType(midi::ProgramChange);
  MIDI3.disconnectCallbackFromType(midi::AfterTouchChannel);
  MIDI3.disconnectCallbackFromType(midi::PitchBend);
  MIDI3.disconnectCallbackFromType(midi::SystemExclusive);
  MIDI3.disconnectCallbackFromType(midi::Clock);
  MIDI3.disconnectCallbackFromType(midi::Start);
  MIDI3.disconnectCallbackFromType(midi::Continue);
  MIDI3.disconnectCallbackFromType(midi::Stop);

  /////// Midi IN A /////////////////////
  MIDI1.disconnectCallbackFromType(midi::NoteOn);
  MIDI1.disconnectCallbackFromType(midi::NoteOff);
  MIDI1.disconnectCallbackFromType(midi::ControlChange);
  MIDI1.disconnectCallbackFromType(midi::ProgramChange);
  MIDI1.disconnectCallbackFromType(midi::AfterTouchChannel);
  MIDI1.disconnectCallbackFromType(midi::PitchBend);
  MIDI1.disconnectCallbackFromType(midi::SystemExclusive);
}
