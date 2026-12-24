#ifndef GAME_GARAGETWEAK_H
#define GAME_GARAGETWEAK_H
// Garage tweak menu (garagetweak.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void LoadGarageValues(void);
void FreeGarageTweak(void);
void ResetTweakFadeTimer(void);
void LeaveGarageTweaks(void);
void DrawGarageTweaks(void);
int HandleGarageInput(int key);
}

#endif
