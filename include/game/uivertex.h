#ifndef GAME_UIVERTEX_H
#define GAME_UIVERTEX_H
#include "game/tvtx.h"

extern "C" {
TVtx CreateUIVertex(u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);
void SetUIVertex(TVtx* vertex, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);
}

#endif
