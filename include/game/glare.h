#ifndef GAME_GLARE_H
#define GAME_GLARE_H
// Single-view boost streaks and their screen-copy texture (glare.cpp).
#include "game/common.h"

void InitializeBlurTexture(void);
void ClearBlurTexture(void);
void InitGlareStreaks(int n);
void SetGlarePower(int i, f32 power);
void SetGlareForJumpCam(void);
void DrawGlare(void);
void ClearGlareStreaks(void);

#endif
