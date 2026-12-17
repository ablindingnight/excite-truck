#ifndef GAME_UIVERTEX_H
#define GAME_UIVERTEX_H
#include "game/math_types.h"
struct UIVertex {Vec3 position; unsigned long color; float u,v;};
typedef char UIVertexSize24[sizeof(UIVertex)==24?1:-1];
extern "C" {void SetUIVertex(UIVertex* vertex, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w); }
#ifdef __cplusplus
extern "C" {
#endif
UIVertex CreateUIVertex(u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);
#ifdef __cplusplus
}
#endif

#endif
