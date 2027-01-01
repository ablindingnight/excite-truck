// Draws the ground in layers and lights trees and small objects from the map under them.
// 1. gmat supplies blocks of triangle fans. Each fan starts with its vertex count followed by indices.
//    Normally the overhead map, two ground textures and the layer weights feed the texture combiner.
//    For each block the first contributing layer replaces the old colour. Later layers add to it.
// 2. Crystal mode uses both textures' alpha maps instead of the weight map. Draw the fans once for
//    colour with depth testing off, then again for depth with colour writes off.
// 3. A model built for several position matrices can share one draw across up to ten instances,
//    each with its own transform, opacity and map coordinates. Other models are drawn one at a time.
//    US tracks have no swlmap.tex, so the game draws the overhead map into a 512 by 512 texture. At that
//    width the processor reads the map colour for each of those other models, at its X and Z (the map
//    must be 32-bit colour). A different width would use a texture matrix instead.
// 4. xlobj uses fans for shadows, decals and road objects. Water uses indexed triangles. When a ripple
//    texture is bound, an indirect texture stage shifts the water sampling coordinates.
// Talks to: groundvis, gmat, xlobj, objplace, tree, water, texture, tevbink, gx, drsurf.
#include "game/drsurf.h"
#include "game/tev.h"
#include "game/drtex.h"
#include "game/common.h"
#include "game/gndtex.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/gxtex.h"
#include "game/texture.h"
#include "game/surf.h"
#include <revolution/GX/GXTypes.h>
#include <revolution/GX/GXAttr.h>
#include <revolution/GX/GXBump.h>
#include <revolution/GX/GXDisplayList.h>
#include <revolution/GX/GXGeometry.h>
#include <revolution/GX/GXLight.h>
#include <revolution/GX/GXPixel.h>
#include <revolution/GX/GXTev.h>
#include <revolution/GX/GXTexture.h>
#include <revolution/GX/GXTransform.h>
#include <revolution/MTX/mtx.h>
#include <revolution/OS/OSAddress.h>
#include <revolution/OS/OSCache.h>
#include "game/plainvec.h"
#include "game/tvtx.h"
#include "game/mathutil.h"
#include <math.h>






#include "game/simplearray.h"
#include "game/round.h"
#include <revolution/GX/GXHardware.h>

namespace {

struct Inst {
    // Model matrix; its x and z also give the second uv, 0.5 + pos / 2048.
    ValMatrix xf;     // offset 0x0
    // 0..1, the instance's vertex alpha.
    f32 alpha;  // offset 0x30
};

struct Batch {
    // The global ground batch owns its instance storage and leaves the referenced model alone on destruction.
    ~Batch(void) {}
    // Instances queued for one display-list call.
    FixedSimpleArray<Inst, 10> list;  // offset 0x0
    // Their model: every DrawGroundModel overwrites it, so all queued ones draw as the latest.
    Surf* model;             // offset 0x214
    // 1 until the first flush, which also sets the vertex format and the position and uv arrays.
    u8 pending;                // offset 0x218
};

}  // namespace



u8 gGroundTevDirty;   // tev setup dirty
s32 gLastGroundTevAlpha;  // last tev alpha
s32 gBoundGroundLayers;  // bound layers
void* gBoundGroundVerts;  // bound vertex array
s32 gBoundGroundVertCount;  // set with gBoundGroundVerts, never read
u8 gGroundTwoPass;      // two-pass models
Surf* gLastGroundModel;  // last model
u8 gGroundDrawing;  // 1 between BeginGroundDraw and EndGroundDraw, never read
u8 gGroundCpuLighting;  // cpu lighting
u8 gGroundCrystalMode;  // crystal mode (the umat key crystal_mode), set by BeginGroundMaterial
u8 gGroundModelBatching;  // batched models
u8* gLightmapTexels;  // lightmap texels
u8 gWaterRippleOn;   // ripple on
f32 gWaterMaskUvScale = 1.0f;
#ifdef __MWERKS__
GXTex* gGroundTextures[3];
#else
// PORT: SetGroundTextureSlot(i, tex) is called with i up to 3 on US data (two textures per layer, weights in 3).
// The game's 3-entry table is followed by a 12-byte local that takes stage 3 (room for 3-5); on the host the next
// object was overwritten. Give the array the six slots the game effectively has.
GXTex* gGroundTextures[6];
#endif
Batch gGroundModelBatch;

// Alpha test from the first ground texture's alpha reference.
void SetupTextureAlphaTest(void) {
    gGroundTwoPass = 0;
    GXTex* t = gGroundTextures[0];
    gGxAlphaRef = t->alphaRef;
    GXSetAlphaCompare(GX_GREATER, t->alphaRef, GX_AOP_OR, GX_NEVER, 0);
}

enum { kGroundModeShadow, kGroundModeRoad, kGroundModeWater };

// Which bound textures a mode uses: kGroundModeShadow one, kGroundModeWater two, kGroundModeRoad three.
void GetGroundLayerTextures(GXTex** out, int mode) {
    switch (mode) {
    case kGroundModeShadow:
        out[0] = gGroundTextures[0];
        break;
    case kGroundModeWater:
        out[0] = gGroundTextures[0];
        out[1] = gGroundTextures[1];
        break;
    case kGroundModeRoad:
        out[0] = gGroundTextures[0];
        out[1] = gGroundTextures[1];
        out[2] = gGroundTextures[2];
        break;
    }
}

// SetupGroundLayerStages uses channel 4 for the first water layer.
// Every other color stage here gets 0xff.
int GetGroundTevChannel(int mode, int layer_index) {
    int r = 0xFF;
    if (mode == kGroundModeWater) {
        if (layer_index == 0) {
            r = 4;
        }
    }
    return r;
}

// Sets TEV stages 0 and 1 to GX_REPLACE, then passes the previous alpha through stage 1.
void SetupGroundTevPassthrough(void) {
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOp(GX_TEVSTAGE1, GX_REPLACE);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_APREV, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
}

// Sets TEV stages 0-3 for kGroundModeRoad (three layers, DrawVertexStrip); SetupGroundTextureRendering calls it.
void SetupTextureEnvironment(void) {
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOp(GX_TEVSTAGE1, GX_PASSCLR);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_TEXA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevOp(GX_TEVSTAGE2, GX_MODULATE);
    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_APREV, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevOp(GX_TEVSTAGE3, GX_PASSCLR);
    GXSetTevAlphaOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE3, GX_CA_ZERO, GX_CA_APREV, GX_CA_TEXA, GX_CA_ZERO);
}

// Loads TEXMTX0 and TEXMTX1 from gBoneVectors[1] and [2] (s = position x * its x, t = position z * its y);
// SetupTextureMatrices calls it.
void LoadGroundTexMatrices(void) {
    f32 first_matrix[2][4] = {0};
    first_matrix[0][0] = gBoneVectors[1].x;
    first_matrix[1][2] = gBoneVectors[1].y;
    f32 second_matrix[2][4] = {0};
    second_matrix[0][0] = gBoneVectors[2].x;
    second_matrix[1][2] = gBoneVectors[2].y;
    GXLoadTexMtxImm(first_matrix, GX_TEXMTX0, GX_MTX_2x4);
    GXLoadTexMtxImm(second_matrix, GX_TEXMTX1, GX_MTX_2x4);
}

// BeginMapMaterial loads texture matrix 0 with a common X and Z scale and a 0.5 offset.
void LoadMapTexMatrix(void) {
    f32 s = gBoneVectors[1].x;
    f32 m[2][4] = {{0.0f, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 0.0f, 0.5f}};
    m[0][0] = s;
    m[1][2] = s;
    GXLoadTexMtxImm(m, GX_TEXMTX0, GX_MTX_2x4);
}

// Loads GX_TEXMTX0 so the water mask uses scaled X and Z with 0.5 added to both coordinates.
void LoadWaterMaskTexMatrix(void) {
    f32 m[2][4] = {{0.0f, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 0.0f, 0.5f}};
    m[0][0] = gWaterMaskUvScale;
    m[1][2] = gWaterMaskUvScale;
    GXLoadTexMtxImm(m, GX_TEXMTX0, GX_MTX_2x4);
}

// Binds each layer's texture (and obj2 to the next map when it has alpha) and its TEV
// order; returns the number of stages.
int SetupGroundLayerStages(GXTex** layers, int mode) {
    int stage = 0;
    int map = 0;
    GXTex* t;
    for (int i = 0; i < gBoundGroundLayers; i++) {
        t = layers[i];
        int base = map;
        GXLoadTexObj(&t->obj, (GXTexMapID)(map++));
        if (t->hasAlpha) {
            int amap = map;
            GXLoadTexObj(&t->obj2, (GXTexMapID)(map++));
            GXSetTevOrder((GXTevStageID)(stage++), (GXTexCoordID)i, (GXTexMapID)amap, GX_COLOR_NULL);
        }
        int color_stage = stage++;
        GXSetTevOrder((GXTevStageID)color_stage, (GXTexCoordID)i, (GXTexMapID)base,
                      (GXChannelID)(GetGroundTevChannel(mode, i)));
    }
    GXSetNumTexGens((u8)gBoundGroundLayers);
    return stage;
}

// Sets up the TEV and texture coordinates for the bound layers; the work is done only when the setup is marked dirty.
void SetupGroundTextureRendering(int mode) {
    if (gGroundTevDirty) {
        gGroundTevDirty = 0;
        SetupTextureAlphaTest();
        GXTex* layers[3];
        GetGroundLayerTextures(layers, mode);
        int stages = SetupGroundLayerStages(layers, mode);
        switch (mode) {
        case kGroundModeShadow:
            SetupGroundTevPassthrough();
            break;
        case kGroundModeRoad:
            SetupTextureEnvironment();
            break;
        case kGroundModeWater:
            GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
            GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_RASA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
            if (stages >= 2) {
                GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_COMP_R8_GT, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_C1, GX_CC_TEXC, GX_CC_A1, GX_CC_CPREV);
                GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_APREV, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
            }
            break;
        }
        GXSetNumTevStages((u8)stages);
        switch (mode) {
        case kGroundModeShadow:
            GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX0, GX_FALSE, GX_PTIDENTITY);
            break;
        case kGroundModeRoad:
            GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX2, GX_FALSE, GX_PTIDENTITY);
            GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX0, GX_FALSE, GX_PTIDENTITY);
            GXSetTexCoordGen2(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX2, GX_FALSE, GX_PTIDENTITY);
            break;
        case kGroundModeWater:
            LoadWaterMaskTexMatrix();
            GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
            GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX0, GX_FALSE, GX_PTIDENTITY);
            break;
        }
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_NOOP);
    }
}

// The first layer replaces what is below (dest factor zero) and the others add to it; skipped in crystal mode.
void SetGroundLayerBlend(int first) {
    if (gGroundCrystalMode) {
        return;
    }
    if (first) {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ZERO, GX_LO_NOOP);
    } else {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_NOOP);
    }
}

// Loads the ground texture matrices, binds gGroundTextures to maps 0-4 and sets up the TEV. Normal mode binds
// slots 0-2, slot 2's alpha and slot 3 (the weight map), then calls SetupTextureGeneration; crystal mode binds
// slots 0-2 with the alphas of slots 1 and 2, calls SetupGroundLayersTev and turns z compare and update off.
void SetupTextureMatrices(int crystalMode) {
    f32 a[2][4] = {{1.0f / 2048, 0.0f, 0.0f, 0.5f + 1.0f / 1024}, {0.0f, 0.0f, -1.0f / 2048, 0.5f - 1.0f / 1024}};
    GXLoadTexMtxImm(a, GX_TEXMTX2, GX_MTX_2x4);
    f32 b[2][4] = {{1.0f / 2048, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 1.0f / 2048, 0.5f}};
    GXLoadTexMtxImm(b, GX_TEXMTX3, GX_MTX_2x4);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
    LoadGroundTexMatrices();
    if (crystalMode == 0) {
        GXLoadTexObj(&gGroundTextures[0]->obj, GX_TEXMAP0);
        GXLoadTexObj(&gGroundTextures[1]->obj, GX_TEXMAP1);
        GXLoadTexObj(&gGroundTextures[2]->obj, GX_TEXMAP2);
        GXLoadTexObj(&gGroundTextures[2]->obj2, GX_TEXMAP3);
        GXLoadTexObj(&gGroundTextures[3]->obj, GX_TEXMAP4);
        SetupTextureGeneration();
    } else {
        GXLoadTexObj(&gGroundTextures[0]->obj, GX_TEXMAP0);
        GXLoadTexObj(&gGroundTextures[1]->obj, GX_TEXMAP1);
        GXLoadTexObj(&gGroundTextures[1]->obj2, GX_TEXMAP2);
        GXLoadTexObj(&gGroundTextures[2]->obj, GX_TEXMAP3);
        GXLoadTexObj(&gGroundTextures[2]->obj2, GX_TEXMAP4);
        SetupGroundLayersTev();
        GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    }
}

// Binds verts (n positions of three floats) as the 16-bit-indexed position array and flushes them from the CPU cache,
// unless they are already bound; DrawGroundLayer and DrawGroundFansAlpha call it.
void SetupVertexAttributes(void* verts, int n) {
    if (gBoundGroundVerts != verts) {
        gBoundGroundVerts = verts;
        gBoundGroundVertCount = n;
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetArray(GX_VA_POS, verts, 0xC);
        DCFlushRange(verts, (u32)(n * 0xC));
    }
}

// The same as SetupVertexAttributes: binds and flushes verts unless they are already bound (DrawVertexStrip calls it).
void BindGroundStripVerts(void* verts, int n) {
    if (gBoundGroundVerts != verts) {
        gBoundGroundVerts = verts;
        gBoundGroundVertCount = n;
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetArray(GX_VA_POS, verts, 0xC);
        DCFlushRange(verts, (u32)(n * 0xC));
    }
}

// The same as SetupVertexAttributes: binds and flushes verts unless they are already bound (DrawXLObjectFans calls it).
void BindGroundFanVerts(void* verts, int n) {
    if (gBoundGroundVerts != verts) {
        gBoundGroundVerts = verts;
        gBoundGroundVertCount = n;
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetArray(GX_VA_POS, verts, 0xC);
        DCFlushRange(verts, (u32)(n * 0xC));
    }
}

// Ground materials, object fans and strips start with no bound vertices,
// one base texture layer and TEV state marked dirty.
void BeginGroundTextureState(void) {
    gBoundGroundVerts = 0;
    gBoundGroundVertCount = 0;
    gGroundTevDirty = 1;
    gLastGroundTevAlpha = -1;
    gGroundTextures[0] = GetBoundBaseTexture();
    gBoundGroundLayers = 1;
}

// Clears the cached ground vertex pointer and its unread count without freeing the vertices.
void ClearGroundVertexArray(void) {
    gBoundGroundVerts = 0;
    gBoundGroundVertCount = 0;
}

// Binds a texture to slot i and counts the leading non-empty slots (at most 3) as the layers in use.
void SetGroundTextureSlot(int i, GXTex* t) {
    if (t) {
        t->lastFrame = gGxFrame;
        t->uses++;
    }
    gGroundTextures[i] = t;
    for (gBoundGroundLayers = 0; gBoundGroundLayers < 3 && gGroundTextures[gBoundGroundLayers]; gBoundGroundLayers++) {
    }
    gGroundTevDirty = 1;
}

// Six callers, all in groundvis.cpp, tree.cpp and water.cpp. Sets gGroundDrawing,
// enables depth testing and writes, and selects one unlit vertex colour channel.
void BeginGroundDraw(void) {
    UseGxLightSet(0);
    DrawColVtxTriangles(0, 0, 0, 0);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    gGroundDrawing = 1;
}

// Resets GX state, selects full constant alpha for TEV stage 0 and clears the ground drawing flag.
void EndGroundDraw(void) {
    ResetGxState();
    GXSetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_8_8);
    gGroundDrawing = 0;
}

// Initializes ground texture state and saves the crystal mode for subsequent ground draws.
void BeginGroundMaterial(int crystalMode) {
    BeginGroundTextureState();
    gGroundCrystalMode = crystalMode;
}

// Clears the ground vertex binding cache and resets TEV swap modes for stages 0 through 4.
void EndGroundMaterial(void) {
    ClearGroundVertexArray();
    ResetTevSwapModes();
}

// Draws triangle fans from an index list in which each fan is a count followed by that many
// indices; n is the total number of entries.
void DrawGroundFans(const u16* idx, int n) {
    while (n > 0) {
        u16 vertex_count = *idx++;
        GXBegin(GX_TRIANGLEFAN, GX_VTXFMT0, vertex_count);
        n -= vertex_count + 1;
        for (int i = 0; i < vertex_count; i++) {
            WGPIPE.us = *idx++;
        }
    }
}

// Draws one block of fans of a ground layer. In crystal mode the colour goes in first with z compare and update
// off, then the fans are drawn again with colour writes off to lay down the depth. layer is not read.
void DrawGroundLayer(void* verts, int nverts, const u16* idx, int n, int first, int layer) {
    SetupTextureMatrices(gGroundCrystalMode);
    SetGroundLayerBlend(first);
    SetupVertexAttributes(verts, nverts);
    DrawGroundFans(idx, n);
    if (gGroundCrystalMode) {
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
        GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
        GXSetColorUpdate(GX_FALSE);
        DrawGroundFans(idx, n);
        GXSetColorUpdate(GX_TRUE);
    }
}

// Starts decal or tree shadow fans with the bound base texture, no cached vertices and dirty TEV state.
void BeginXLObjectFans(void) { BeginGroundTextureState(); }

// Clears the cached vertex pointer and count after a group of decal or tree shadow fans.
void EndXLObjectFans(void) { ClearGroundVertexArray(); }

// Draws the triangle fans in idx (each a count, then its indices; n entries) in kGroundModeShadow (one texture);
// xlobj.cpp draws its shadow items (types 0 and 1) through it, one fan at a time.
void DrawXLObjectFans(void* verts, int nverts, const u16* idx, int n) {
    SetupGroundTextureRendering(kGroundModeShadow);
    BindGroundFanVerts(verts, nverts);
    const u16* index_cursor = idx;
    int left = n;
    while (left > 0) {
        u16 vertex_count = *index_cursor++;
        GXBegin(GX_TRIANGLEFAN, GX_VTXFMT0, vertex_count);
        left -= vertex_count + 1;
        for (int i = 0; i < vertex_count; i++) {
            WGPIPE.us = *index_cursor++;
        }
    }
}

// Resets ground state to the bound base texture before setting up the road strip layers.
void BeginVertexStrips(void) { BeginGroundTextureState(); }

// Forgets the ground vertex array and its count after road strips finish using the extra texture layers.
void EndVertexStrips(void) { ClearGroundVertexArray(); }

// Draws the triangle fans in idx (each a count, then its indices; n entries) in kGroundModeRoad (three layers);
// xlobj.cpp's DrawEntryStrips draws the road object items (type 2) through it.
void DrawVertexStrip(void* verts, int nverts, const u16* idx, int n) {
    SetupGroundTextureRendering(kGroundModeRoad);
    BindGroundStripVerts(verts, nverts);
    const u16* index_cursor = idx;
    int left = n;
    while (left > 0) {
        u16 vertex_count = *index_cursor++;
        GXBegin(GX_TRIANGLEFAN, GX_VTXFMT0, vertex_count);
        left -= vertex_count + 1;
        for (int i = 0; i < vertex_count; i++) {
            WGPIPE.us = *index_cursor++;
        }
    }
}

// Starts the material gmat's DrawWorldMap and DrawOcean draw through: slot 0 is the bound base texture (the SWL
// map), and tex (the worldmap or oceanmap texture) goes in slot 1. TEXMTX0 gives s = position x and t = position
// z, both times gBoneVectors[1].x, plus 0.5.
void BeginMapMaterial(s32 tex) {
    BeginGroundTextureState();
    LoadMapTexMatrix();
    SetGroundLayerTexture(tex, 1);
    GXLoadTexObj(&gGroundTextures[0]->obj, GX_TEXMAP0);
    GXLoadTexObj(&gGroundTextures[1]->obj, GX_TEXMAP1);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
    SetupOceanTev();
}

// Clears the ground vertex binding cache, resets TEV swaps on stages 0 and 1 and reapplies the blend mode.
void EndMapMaterial(void) {
    ClearGroundVertexArray();
    EndOceanTev();
}

// Draws fans with a constant alpha taken from gBoneVectors[1].z, rounded and clamped to 0..255.
void DrawGroundFansAlpha(void* verts, int nverts, const u16* idx, int n) {
    SetupVertexAttributes(verts, nverts);
    f32 opacity = gBoneVectors[1].z;
    u8 a = ClampByte(Round(255.0f * opacity));
    if (a != gLastGroundTevAlpha) {
        GXColor c;
        c.a = a;
        c.r = c.g = c.b = 0xFF;
        gLastGroundTevAlpha = a;
        GXSetTevColor(GX_TEVREG0, c);
    }
    const u16* index_cursor = idx;
    int left = n;
    while (left > 0) {
        u16 c = *index_cursor++;
        GXBegin(GX_TRIANGLEFAN, GX_VTXFMT0, c);
        left -= c + 1;
        for (int i = 0; i < c; i++) {
            WGPIPE.us = *index_cursor++;
        }
    }
}

// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {
// Passes the surface pointer through unchanged for the ground model format check and batch flush.
Surf* fn_802DC628(Surf* m) { return m; }
}

// Takes the texel data of the first ground texture for CPU lighting; panics unless it is 512 wide and in format 6.
void SetCpuLightTexture(void) {
    GXTex* t = gGroundTextures[0];
    if (GXGetTexObjFmt(&t->obj) != 6) {
        GamePanic("I only cpu-light from 8888 textures");
    }
    if (GXGetTexObjWidth(&t->obj) != 0x200) {
        GamePanic("I only cpu-light from 512x512 textures");
    }
    gLightmapTexels = (u8*)OSPhysicalToCached((u32)GXGetTexObjData(&t->obj));
}

// Reads one texel (x, y) of the 512 wide texture from its 4 by 4 tiles.
u32 ReadGroundTexel(int x, int y) {
    u16* p = (u16*)(gLightmapTexels + ((x / 4) + (y / 4) * 128) * 64 + ((x % 4) + (y % 4) * 4) * 16 / 8);
#ifdef __MWERKS__
    return (p[0] << 16) | p[0x10];
#else  // PORT: the texel bytes are A R, then G B 32 bytes later, in any byte order
    const u8* b = (const u8*)p;
    return (u32)b[0] << 24 | b[1] << 16 | b[0x20] << 8 | b[0x21];
#endif
}

// Starts drawing models over the ground. Batching is used when the model's format is VF_DXL_NMATRIX_LMSURF;
// otherwise the lighting comes from the lightmap by CPU (when the first texture is 512 wide) or a texture matrix.
void BeginGroundModelBatch(Surf* model, s32 tex) {
    BeginGroundTextureState();
    gLastGroundModel = 0;
    SetGroundLayerTexture(tex, 1);
    InvertCameraMatrix();
    const GXTex* t = gGroundTextures[1];
    u8 hasAlpha = t->hasAlpha;
    gGroundModelBatching = fn_802DC628(model)->fmt == VF_DXL_NMATRIX_LMSURF ? 1 : 0;
    gGroundCpuLighting = GXGetTexObjWidth(&gGroundTextures[0]->obj) == 0x200 ? 1 : 0;
    GXLoadTexObj(&gGroundTextures[0]->obj, GX_TEXMAP0);
    GXLoadTexObj(&t->obj, GX_TEXMAP1);
    if (hasAlpha) {
        GXLoadTexObj(&t->obj2, GX_TEXMAP2);
    }
    if (gGroundModelBatching) {
        if (hasAlpha) {
            SetupGroundBatchAlphaTev();
        } else {
            SetupGroundBatchTev();
        }
        gGroundTwoPass = 0;
    } else {
        if (gGroundCpuLighting) {
            if (hasAlpha) {
                SetupGroundCpuLitAlphaTev();
            } else {
                SetupGroundCpuLitTev();
            }
            SetCpuLightTexture();
        } else if (hasAlpha) {
            SetupGroundAlphaTev();
        } else {
            SetupGroundTev();
        }
        gGroundTwoPass = (t->flags >> 3) & 1;
    }
    GXSetAlphaCompare(GX_GREATER, t->alphaRef, GX_AOP_OR, GX_NEVER, 0);
    gGxAlphaRef = t->alphaRef;
    gGroundModelBatch.list.count = 0;
    gGroundModelBatch.model = 0;
    gGroundModelBatch.pending = 1;
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_NOOP);
}

struct BatchUV {
    f32 u, v;
};

// If both temporary arrays are available, draw the queued instances with one display list, using each
// transform, alpha and map coordinates from X and Z. Empty the queue even if allocation failed.
static inline void FlushBatch(void) {
    u32* colors = (u32*)AllocDynData(0x28);
    BatchUV* uvs = (BatchUV*)AllocDynData(0x50);
    if (colors && uvs) {
        if (gGroundModelBatch.pending) {
            drSurfSetVtxDesc(gGroundModelBatch.model);
        }
        Surf* m = fn_802DC628(gGroundModelBatch.model);
        int n = gGroundModelBatch.list.count;
        int i;
        for (i = 0; i < n; i++) {
            Inst* e = &gGroundModelBatch.list[i];
            u8 a = 255.0f * e->alpha;
            colors[i] = 0xFFFFFF00 | (u8)ClampByte(a);
            uvs[i].u = 0.5f + e->xf.pos.x / 2048.0f;
            uvs[i].v = 0.5f + e->xf.pos.z / 2048.0f;
            LoadGxPositionMatrix(&e->xf, i);
        }
        if (i < 10) {
            f32 zero[3][4];
            PSMTXScale(zero, 0.0f, 0.0f, 0.0f);
            for (; i < 10; i++) {
                GXLoadPosMtxImm(zero, (u32)(i * 3));
            }
        }
        if (gGroundModelBatch.pending) {
            GXSetArray(GX_VA_POS, m->verts, 0xC);
            GXSetArray(GX_VA_TEX0, m->uv, 4);
        }
        GXSetArray(GX_VA_CLR0, colors, 4);
        GXSetArray(GX_VA_TEX1, uvs, 8);
        GXCallDisplayList(m->dl, m->dlSize);
        gGroundModelBatch.pending = 0;
    }
    gGroundModelBatch.list.count = 0;
    gGroundModelBatch.model = 0;
}

// ObjectPlacer::Draw, DrawTreeModels, DrawTreeBillboards and DrawFarBillboards
// flush pending models here, then clear ground texture slot 1 and the vertex array.
void EndGroundModelBatch(void) {
    if (gGroundModelBatch.list.count > 0) {
        FlushBatch();
    }
    SetGroundLayerTexture(-1, 1);
    ClearGroundVertexArray();
}

// Draws one model. Batched ones are queued and flushed when the list is full; others are lit from the texel under the
// model's x, z position (CPU) or a texture matrix built from it.
void DrawGroundModel(Surf* model, const ValMatrix* xf, f32 alpha) {
    if (gGroundModelBatching) {
        gGroundModelBatch.model = model;
        Inst* e = gGroundModelBatch.list.Add();
        e->xf = *xf;
        e->alpha = alpha;
        if (gGroundModelBatch.list.count + 1 > gGroundModelBatch.list.cap) {
            FlushBatch();
        }
        return;
    }
    if (gGroundCpuLighting) {
        int a = ClampByte(Round(255.0f * alpha));
        u32 c = ReadGroundTexel((int)xf->pos.x / 4 + 0x100, (int)xf->pos.z / 4 + 0x100);
        GXColor k;
        k.r = c >> 16;
        k.g = c >> 8;
        k.b = c;
        k.a = a;
        GXSetTevKColor(GX_KCOLOR1, k);
    } else {
        f32 m[2][4];
        m[0][0] = 0.0f;
        m[0][1] = 0.0f;
        m[0][2] = 0.0f;
        m[0][3] = 0.5f + xf->pos.x / 2048.0f;
        m[1][0] = 0.0f;
        m[1][1] = 0.0f;
        m[1][2] = 0.0f;
        m[1][3] = 0.5f + xf->pos.z / 2048.0f;
        LoadTextureMatrix(0, m);
        u8 a = ClampByte(Round(255.0f * alpha));
        if (a != gLastGroundTevAlpha) {
            GXColor k;
            k.a = a;
            k.r = k.g = k.b = 0xFF;
            GXSetTevKColor(GX_KCOLOR1, k);
        }
    }
    LoadGxPosMtx0(xf);
    if (gLastGroundModel != model) {
        gLastGroundModel = model;
        if (gGroundTwoPass) {
            drSurfDrawTwoPass(model);
        } else {
            drSurfDraw(model);
        }
    } else if (gGroundTwoPass) {
        SetAlphaPassState(0);
        GXCallDisplayList(model->dl, model->dlSize);
        SetAlphaPassState(1);
        GXCallDisplayList(model->dl, model->dlSize);
    } else {
        GXCallDisplayList(model->dl, model->dlSize);
    }
}

// With a ripple texture, uses base-two logs of five times the scale and of 128 to set the indirect matrix exponent.
static inline f32 Log2(f32 x) { return log2(x); }

// Starts the water material: tex (the water mask, watermsk.tex) goes in slot 1 unless it is -2, and unless ind
// is -2 the indirect texture (ripple) is set up scaled by scale. target and deepColor are not read: TEVREG1 gets
// a fixed grey 0xC0C0C0 with alpha 0x14.
void BeginWaterMaterial(s32 target, s32 ind, f32 scale, f32 uvScale, s32 tex, u32 deepColor) {
    gWaterMaskUvScale = uvScale;
    BeginGroundTextureState();
    if (tex != -2) {
        SetGroundLayerTexture(tex, 1);
    }
    SetupGroundTextureRendering(kGroundModeWater);
    if (ind != -2) {
        gWaterRippleOn = 1;
        f32 size = 5.0f * scale;
        f32 l = Log2(size);
        f32 d = Log2(128.0f) - l;
        f32 e = ceil(0.1f + FAbs(d));
        f32 sign = d > 0.0f ? 1.0f : -1.0f;
        int s = sign * e;
        s = MinI(MaxI(s, -46), 17);
        f32 p = pow(2.0, (f32)s);
        f32 amt = (size / 128.0f) / p;
        SetIndirectTexture(GetGxTexture(ind), amt, amt, s);
        GXSetNumIndStages(1);
        GXSetTevIndirect(GX_TEVSTAGE0, GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_ST, GX_ITM_0, GX_ITW_OFF, GX_ITW_OFF, GX_FALSE,
                         GX_FALSE, GX_ITBA_OFF);
        GXSetIndTexOrder(GX_INDTEXSTAGE0, (GXTexCoordID)gBoundGroundLayers, GX_TEXMAP2);
        GXSetNumTexGens((u8)(gBoundGroundLayers + 1));
        GXSetTexCoordGen2((GXTexCoordID)gBoundGroundLayers, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX2, GX_FALSE,
                          GX_PTIDENTITY);
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
    GXSetVtxDesc(GX_VA_CLR0, GX_INDEX16);
    GXSetVtxDesc(GX_VA_TEX0, GX_INDEX16);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXColor c;
    c.r = 0xC0;
    c.g = 0xC0;
    c.b = 0xC0;
    c.a = 0x14;
    GXSetTevColor(GX_TEVREG1, c);
}

// Ends the water material and switches the indirect stages off.
void EndWaterMaterial(void) {
    if (gWaterRippleOn) {
        ClearIndirectTexture();
        gWaterRippleOn = 0;
    }
    ClearGroundVertexArray();
    SetGroundLayerTexture(-1, 1);
    GXSetNumIndStages(0);
    GXSetTevDirect(GX_TEVSTAGE0);
}

// Draws count triangle indices from the vertex array (each index is also used for the color and texture coordinates).
void DrawWaterGeometry(TVtx* verts, int n, const u16* idx, int count) {
    GXSetArray(GX_VA_POS, &verts->pos, (u8)sizeof(TVtx));
    GXSetArray(GX_VA_CLR0, &verts->color, (u8)sizeof(TVtx));
    GXSetArray(GX_VA_TEX0, &verts->u, (u8)sizeof(TVtx));
    DCFlushRange(verts, n * sizeof(TVtx));
    GXBegin(GX_TRIANGLES, GX_VTXFMT0, (u16)count);
    for (int i = 0; i < count; i++) {
        u16 k = idx[i];
        WGPIPE.us = k;
        WGPIPE.us = k;
        WGPIPE.us = k;
    }
}

// Requests dynamic draw storage for water vertices. The water pass asks for 0x6000 bytes.
void* GroundAllocDrawData(u32 size) { return AllocDynData(size); }
