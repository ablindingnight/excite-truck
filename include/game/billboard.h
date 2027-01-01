#ifndef GAME_BILLBOARD_H
#define GAME_BILLBOARD_H
// Draws squares that face the camera for dust from the rear tyres.
#include "game/common.h"

int BeginBillboards(int n);
void EndBillboards(void);
void DrawBillboardQuad(u32 color, u32 flags, f32 size, f32 x, f32 y, f32 z);

#endif
