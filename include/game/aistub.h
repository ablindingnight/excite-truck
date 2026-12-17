#ifndef GAME_AISTUB_H
#define GAME_AISTUB_H
// Handles computer driver events during race state changes.
#include "game/common.h"

extern "C" {
void OnAiGridSetup(int n);
void OnAiRaceDataFreed(void);
void OnAiRaceReset(void);
void AiStubModeDraw(void);
int AiStubModeKey(int key);
void OnAiCarActivated(s32 idx);
void OnAiCarDeactivated(s32 idx);
void OnAiPhysicsResumed(void);
}

#endif
