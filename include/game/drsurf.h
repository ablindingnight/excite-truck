// Surface drawing, vertex formats, and deformation queues.
#ifndef GAME_DRSURF_H
#define GAME_DRSURF_H

#include "game/common.h"

// Surf::fmt, the vertex format: it picks the draw function (DrawSurfByFormat) and the vertex struct. The game's
// prefix is VF_ (its panic string names VF_DXL_NMATRIX_LMSURF); these are the game's formats, not
// revolution/VF.h's VF_OK / VF_ERROR_*. The other names follow the draw functions. 0x10 and 0x12 (skinned or
// unskinned positions, normals passed through, texture modes 2 and 1) and 0x1A / 0x1B (camera-facing) stay numbers.
enum VertexFormat {
    VF_NRM_TEX = 0xA,
    VF_CLR16_TEX = 0xB,
    VF_TWO_TEX = 0xC,
    VF_SKIN_TWO_TEX = 0xD,
    VF_SKIN_NRM_TEX = 0xE,
    VF_MATRIX_SKIN = 0xF,
    VF_SHADOW_VOLUME = 0x11,
    VF_SKIN_CLR_TEX = 0x13,
    VF_OFFSET_MATRIX = 0x14,
    VF_MORPH = 0x15,
    VF_SKIN_MORPH = 0x16,
    VF_DISTANCE_FADE = 0x17,
    VF_YMORPH = 0x18,
    VF_SKIN_YMORPH = 0x19,
    VF_CLR32_TEX = 0x1C,
    VF_DXL_NMATRIX_LMSURF = 0x1D,
    VF_TEX = 0x1E
};

union MPrim;
struct Surf;

void InitVertexFormats(void);
void ShutdownVertexFormats(void);
// Draws n indices of TVtx vertices (xyz, an ARGB colour word, uv: 24 bytes each) as triangles; vertexCount is not read.
void DrawColVtxTriangles(const void* vertices, int vertexCount, const u16* idx, int n);
void drSurfSetVtxDesc(Surf* s);
void drSurfDraw(Surf* s);
void drSurfDrawTwoPass(Surf* s);
void FixupSurf(Surf* s, u32 base, const char* name);
void drFreeSurface(MPrim* );
void drBuildSurfaceDisplayList(MPrim* );
void SetShadowExtrusion(f32 x);
void SetMorphWeight(int i, f32 w);
void ResetVertexFormatState(void);
void ProcessDeformQueues(void);
void SetDrawMirrored(u8 on);
void SetEnvMapActive(u8 on);

#endif
