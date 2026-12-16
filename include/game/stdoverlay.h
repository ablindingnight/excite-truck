#ifndef GAME_STDOVERLAY_H
#define GAME_STDOVERLAY_H
// stdoverlay.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include <math.h>

void DrawContinueOverlay(void);
void DrawScoreOverlays(int view, int score);

static inline f32 SinePulse(s32 frame, int period) {
    f32 s = sin(6.2831855f * (f32)(frame % period) / (f32)period);
    return 0.5f + 0.5f * s;
}

void DrawLapTitleOverlay(int player);
void DrawOutOfTimeOverlay(void);
void DrawOverheatOverlay(int player);
void InitOverlays(void);
void ResetOverlays(void);
void ShutdownOverlays(void);

#endif
