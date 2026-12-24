#ifndef GAME_GLARE_H
#define GAME_GLARE_H
// Screen glare (glare.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void InitializeBlurTexture(void);
void ClearBlurTexture(void);
void InitGlareStreaks(int n);
void SetGlarePower(int i, f32 power);
void SetGlareForJumpCam(void);
void DrawGlare(void);
void ClearGlareStreaks(void);
}

#endif
