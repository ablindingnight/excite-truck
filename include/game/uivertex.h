#ifndef GAME_UIVERTEX_H
#define GAME_UIVERTEX_H

// Constructors/setters for textured 2D UI vertices (TVtx; used by uidraw and HUD overlays).
#include "game/tvtx.h"

extern "C" {
TVtx CreateUIVertex(u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);
void SetUIVertex(TVtx* vertex, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);
}

#endif
