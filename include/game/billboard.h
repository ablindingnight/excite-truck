#ifndef GAME_BILLBOARD_H
#define GAME_BILLBOARD_H
// Camera-facing billboard quads (billboard.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
int BeginBillboards(int n);
void EndBillboards(void);
void DrawBillboardQuad(u32 color, u32 flags, f32 size, f32 x, f32 y, f32 z);
}

#endif
