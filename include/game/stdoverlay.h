#ifndef GAME_STDOVERLAY_H
#define GAME_STDOVERLAY_H
// stdoverlay.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include <math.h>

static inline f32 SinePulse(s32 frame, int period) {
    f32 s = sin(6.2831855f * (f32)(frame % period) / (f32)period);
    return 0.5f + 0.5f * s;
}

void InitOverlays(void);
void ShutdownOverlays(void);
void ResetOverlays(void);
void DrawScoreOverlays(int view, int score);
void DrawOverheatOverlay(int player);
void DrawLapTitleOverlay(int player);
void DrawContinueOverlay(void);
void DrawOutOfTimeOverlay(void);

#endif
