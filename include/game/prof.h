#ifndef GAME_PROF_H
#define GAME_PROF_H
// Times game tasks and displays their running costs.
#include "game/common.h"

extern "C" {
int InitializeProfileData(void);
void PrintProfileTraceList(void);
void ResetProf(void);
u32 ProfGetMilliseconds(void);
void ProfModeDraw(void);
int ProfModeKey(int key);
void ProfOnMemOp(void);
void ProfAdvanceRenderFrame(void);
s32 ProfAdvancePhysicsTick(void);
}

#endif
