#ifndef GAME_JUMPCAM_H
#define GAME_JUMPCAM_H
// jumpcam.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
int SelectJumpCam(int player, int cam);
int GetJumpCamBlend(int player, f32* out);
void UpdateJumpCams(void);
void InitializeSoundEffects(void);
void FreeJumpCams(void);
void ClearJumpCamStates(void);
int IsPlayerActive(int player);
}

#endif
