#ifndef GAME_PROF_H
#define GAME_PROF_H
// Profiler, mostly stripped from the release build: counts render frames and physics ticks and keeps the running time.
#include "game/common.h"

int InitializeProfileData(void);
void PrintProfileTraceList(void);
void ResetProf(void);
u32 ProfGetMilliseconds(void);
void ProfModeDraw(void);
int ProfModeKey(int key);
void ProfOnMemOp(void);
void ProfAdvanceRenderFrame(void);
s32 ProfAdvancePhysicsTick(void);

#endif
