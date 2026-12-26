#ifndef GAME_JUMPCAM_H
#define GAME_JUMPCAM_H
// jumpcam.cpp's functions that other files call, as it defines them.
#include "game/common.h"

int SelectJumpCam(int player, int cam);
int GetJumpCamBlend(int player, f32* out);
void UpdateJumpCams(void);
void InitializeSoundEffects(void);
void FreeJumpCams(void);
void ClearJumpCamStates(void);
int IsJumpCamActive(int player);

#endif
