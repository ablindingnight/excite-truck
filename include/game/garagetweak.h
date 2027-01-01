#ifndef GAME_GARAGETWEAK_H
#define GAME_GARAGETWEAK_H
// Race setup and cleanup load and free the tuning layout (garagetweak.cpp).
#include "game/common.h"

void LoadGarageValues(void);
void FreeGarageTweak(void);
// Unused: screen mode 20's hooks. The volume menu cannot reach its edit row.
void ResetTweakFadeTimer(void);
void LeaveGarageTweaks(void);
void DrawGarageTweaks(void);
int HandleGarageInput(int key);

#endif
