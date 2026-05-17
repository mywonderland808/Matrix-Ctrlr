/*
   midiclock stuff inspired by sparkfun and mstimer2 lib

   other solution : https://github.com/DieterVDW/arduino-midi-clock/blob/master/MIDI-Clock.ino

   https://www.arduino.cc/en/Reference/Long
   https://github.com/thomasfredericks/Metro-Arduino-Wiring/tree/master/Metro

   solution: http://playground.arduino.cc/Main/FlexiTimer2 with PPQNDIV in resolution 2880 pulses/min at 120bpm

*/
#include "arp.h"
#include "seq.h"
#include "define.h"
#include "Midi.h"
#include <uClock.h>
#include "hostlink.h"
#define PPQNDIV 96
#define INTERNAL_CLOCK_PPQN_PER_QUARTER 24
#define INTERNAL_CLOCK_LED_OFF_AFTER_TICK 5

static uint8_t ticks, prev_ticks;
volatile uint8_t internalClockTickPending;

//////////////////////////////////////////////////////////////////////////////////////////
// initialisation de mClock
//////////////////////////////////////////////////////////////////////////////////////////
void mClockInit()
{
  internalClockTickPending = 0;
  // Inits the clock
  uClock.init();
  running = false;
  send_start = false;
  send_stop = true;
  send_tick = false;
  // Set the callback function for the clock output to send MIDI Sync message.
  uClock.setOnOutputPPQN(ClockOut96PPQN);
  // Set the callback function for MIDI Start and Stop messages.
  uClock.setOnClockStart(onClockStart);
  uClock.setOnClockStop(onClockStop);
  // Set the clock BPM to 126 BPM
  uClock.setTempo(bpm);

  // Starts the clock, tick-tac-tick-tac...
  uClock.start();
}

//////////////////////////////////////////////////////////////////////////////////////////
// The callback function wich will be called when clock starts by using Clock.start() method.
////////////////////////////////////////////////////////////////////////////////////////////
void onClockStart()
{
  MIDI3.sendRealTime(Start);
  send_start = false;
  if (!hostlink_import_active)
    Serial.println(F("send_start"));
  ticks = 0;

  // Next tick comes immediately...
  // it also resets the timer
  send_tick = true;
}

//////////////////////////////////////////////////////////////////////////////////////////
// The callback function wich will be called when clock stops by using Clock.stop() method.
////////////////////////////////////////////////////////////////////////////////////////////
void onClockStop()
{
  //MIDI3.sendRealTime(Stop);
  send_stop = false;
  prev_ticks = ticks ;
  if (!hostlink_import_active)
    Serial.println(F("send_stop"));
}

void mClock_SuspendForHostImport(void)
{
  uClock.stop();
  send_tick = false;
}

void mClock_ResumeAfterHostImport(void)
{
  send_tick = true;
  uClock.setTempo(bpm);
  uClock.start();
}

////////////////////////////////////////////////////////////////////////////////////////////
// uClock PPQN callback (96 PPQN): ISR-safe — only queue a tick; ARP/SEQ/MIDI in loop().
//////////////////////////////////////////////////////////////////////////////////////////
void ClockOut96PPQN(uint32_t tick_)
{
  (void)tick_;
  if (send_tick && systmClock == INTCLK)
    internalClockTickPending = 1;
}

////////////////////////////////////////////////////////////////////////////////////////////
// Drain internal-clock tick queued from ClockOut96PPQN (main loop context).
//////////////////////////////////////////////////////////////////////////////////////////
void ServiceInternalClockFromMain(void)
{
  if (!internalClockTickPending)
    return;

  internalClockTickPending = 0;

  if (!send_tick || systmClock != INTCLK)
    return;

  /* Send MIDI_CLOCK to external gears -> Core out */
  MIDI3.sendRealTime(Clock);

  /* Flash on each beat during a half quarter (metronome): 6 pulses x 4 = 24 ppqn */
  if (ticks > INTERNAL_CLOCK_LED_OFF_AFTER_TICK)
    DOUT_PinSet(DOUT_ACTIVITY2, 0); // heartbeat led
  else
    DOUT_PinSet(DOUT_ACTIVITY2, 1);

  ++ticks; // increment tick count
  if (ticks >= INTERNAL_CLOCK_PPQN_PER_QUARTER)
    ticks = 0;

  ARP_PlayFromClockTick(); // arpeggiate from the beginning
  SEQ_PlayFromClockTick(); // sequence from the beginning
}
