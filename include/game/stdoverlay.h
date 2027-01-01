#ifndef GAME_STDOVERLAY_H
#define GAME_STDOVERLAY_H
// Shared score, heat, lap title and results displays. The event chooses when to draw them.
#include "game/common.h"
#include <math.h>

// Maps a sine wave to [0, 1] using the frame modulo the period. Both callers use the physics frame.
static inline f32 SinePulse(s32 frame, int period) {
    f32 s = sin(2.0f * M_PI * (frame % period) / period);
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
