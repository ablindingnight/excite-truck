#ifndef GAME_JUMPCAM_H
#define GAME_JUMPCAM_H
// Physics owns setup, reset, update and teardown. The camera and driver checks see inactive jump cameras.
#include "game/common.h"

int SelectJumpCam(int player, int cam);
int GetJumpCamBlend(int player, f32* out);
void UpdateJumpCams(void);
void InitializeSoundEffects(void);
void FreeJumpCams(void);
void ClearJumpCamStates(void);
int IsJumpCamActive(int player);

#endif
