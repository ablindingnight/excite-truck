#ifndef GAME_AISTUB_H
#define GAME_AISTUB_H
// Empty steps in truck tracking and computer driving. The unused display would handle no keys.
#include "game/common.h"

void OnAiGridSetup(int n);
void OnAiRaceDataFreed(void);
void OnAiRaceReset(void);
void AiStubModeDraw(void);
int AiStubModeKey(int key);
void OnAiCarActivated(s32 idx);
void OnAiCarDeactivated(s32 idx);
void OnAiPhysicsResumed(void);

#endif
