#ifndef mclock_h
#define mclock_h

void mClockInit(void);
void onClockStart(void);
void onClockStop(void);
void ClockOut96PPQN(uint32_t tick_);
void ServiceInternalClockFromMain(void);
void mClock_SuspendForHostImport(void);
void mClock_ResumeAfterHostImport(void);

#endif
