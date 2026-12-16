// Surface drawing, vertex formats, and deformation queues.
#ifndef GAME_DRSURF_H
#define GAME_DRSURF_H

#include "game/common.h"

union MPrim;
struct Surf;

#ifdef __cplusplus
extern "C" {
#endif
void InitVertexFormats(void);
void ShutdownVertexFormats(void);
// Packed xyz floats, RGBA colour word, and uv floats: 24 bytes per vertex.
void DrawColVtxTriangles(const void* vertices, int unused, const u16* idx, int n);
void drSurfSetVtxDesc(Surf* s);
void drSurfDraw(Surf* s);
void drSurfDrawTwoPass(Surf* s);
void FixupSurf(Surf* s, u32 base, const char* name);
void drFreeSurface(MPrim* unused);
void drBuildSurfaceDisplayList(MPrim* unused);
void SetShadowExtrusion(f32 x);
void SetMorphWeight(int i, f32 w);
void ResetVertexFormatState(void);
void ProcessDeformQueues(void);
void SetDrawMirrored(u8 on);
void SetEnvMapActive(u8 on);
#ifdef __cplusplus
}
#endif

#endif
