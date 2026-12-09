// Ground texture renderer (0x802DB2D4-0x802DD4FC): the TEV/texgen setups for the ground layers (up to
// three bound layer textures blended by mode), the indexed triangle-strip emitter the ground builder
// draws through, the per-instance model batcher that lights small objects from the ground lightmap
// (a CPU texel fetch from the 512x512 RGBA8 layer or a per-model texture matrix) and the indirect
// ripple pass. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/gxtex.h"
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
#include <revolution/OS/OSCache.h>
#include "game/plainvec.h"
#include "game/wvert.h"
#include "game/mathutil.h"

extern "C" {
void GamePanic(const char* fmt, ...);  // fatal
double log2(double x);
double ceil(double x);
double pow(double x, double y);
void SetGroundLayerTexture(s32 tex, int stage);
void* AllocDynData(u32 size);  // frame allocation
void UseGxLightSet(int a);
void DrawColVtxTriangles(int a, int b, int c, int d);
void ResetGxState(void);
void SetupTextureGeneration(void);
void fn_802E0684(void);
void ResetTevSwapModes(void);
void SetupOceanTev(void);
void EndOceanTev(void);
void InvertCameraMatrix(void);
void SetupGroundBatchAlphaTev(void);
void SetupGroundBatchTev(void);
void SetupGroundCpuLitAlphaTev(void);
void SetupTextureStage(void);
void SetupGroundAlphaTev(void);
void SetupGroundTev(void);
void LoadGxPositionMatrix(const void* xf, int i);
void fn_802D2F70(const void* xf);
void LoadTextureMatrix(int i, f32 m[2][4]);
void SetAlphaPassState(int pass);
s32 GetGxTexture(s32 tex);
void SetIndirectTexture(s32 tex, f32 u, f32 v, int scale);
void ClearIndirectTexture(void);
void fn_802D6B54(struct Surf* m);
void fn_802D6B78(struct Surf* m);
void fn_802D6B7C(struct Surf* m);

// GXTexObj: the SDK's.

// GXColor: the SDK's.

}

union WGPipe {
    u8 uc;
    u16 us;
    f32 f;
};

#define WGPIPE (*(volatile WGPipe*)0xCC008000)

struct GXf {
    f32 m[12];
};

extern BVec gBoneVectors[81];
extern u8 gGxAlphaRef;
extern u32 gGxFrame;
extern "C" GXTex* GetBoundBaseTexture(void);

#include "game/vecbase.h"
#include "game/round.h"

template <class T, int N>
struct InlineVec : VecBase<T> {
    InlineVec(void) : VecBase<T>(buf, N) {}
    ~InlineVec(void) {}
    T buf[N];  // offset 0xC
};

namespace {

struct Inst {
    GXf xf;     // offset 0x0
    f32 alpha;  // offset 0x30
};

struct Batch {
    ~Batch(void) {}
    InlineVec<Inst, 10> list;  // offset 0x0
    Surf* model;             // offset 0x214
    u8 pending;                // offset 0x218
};

}  // namespace


static inline GXColor Rgba(u8 r, u8 g, u8 b, u8 a) {
    GXColor c;
    c.r = r;
    c.g = g;
    c.b = b;
    c.a = a;
    return c;
}


static const u16 lbl_8055FE98 = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055FE9A = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055FE9C = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
u8 gGroundTevDirty;   // tev setup dirty
s32 gLastGroundTevAlpha;  // last tev alpha
s32 gBoundGroundLayers;  // bound layers
void* gBoundGroundVerts;  // bound vertex array
s32 gBoundGroundVertCount;
u8 gGroundTwoPass;      // two-pass models
Surf* gLastGroundModel;  // last model
u8 gGroundDrawing;
u8 gGroundCpuLighting;  // cpu lighting
u8 gGroundDepthPrepass;  // depth prepass
u8 gGroundModelBatching;  // batched models
u8* gLightmapTexels;  // lightmap texels
u8 gWaterRippleOn;   // ripple on
f32 gGroundTexUvScale = 1.0f;
#ifdef __MWERKS__
GXTex* gGroundTextures[3];
#else
// PORT: SetGroundTextureSlot(i, tex) is called with i up to 5. Retail's 3-entry table at 0x804DB468 is followed by the
// 12-byte local at 0x804DB474, which takes stages 3-5; on the host the next object was overwritten. Give the
// array the six slots retail effectively has.
GXTex* gGroundTextures[6];
#endif
Batch gGroundModelBatch;

extern "C" {

void SetupTextureAlphaTest(void) {
    gGroundTwoPass = 0;
    GXTex* t = gGroundTextures[0];
    gGxAlphaRef = t->alphaRef;
    GXSetAlphaCompare((GXCompare)4, (u8)t->alphaRef, (GXAlphaOp)1, (GXCompare)0, (u8)0);
}

void GetGroundLayerTextures(GXTex** out, int mode) {
    switch (mode) {
    case 0:
        out[0] = gGroundTextures[0];
        break;
    case 2:
        out[0] = gGroundTextures[0];
        out[1] = gGroundTextures[1];
        break;
    case 1:
        out[0] = gGroundTextures[0];
        out[1] = gGroundTextures[1];
        out[2] = gGroundTextures[2];
        break;
    }
}

int GetGroundTevChannel(int mode, int i) {
    int r = 0xFF;
    if (mode == 2) {
        if (i == 0) {
            r = 4;
        }
    }
    return r;
}

void fn_802DB394(void) {
    GXSetTevOp((GXTevStageID)0, (GXTevMode)3);
    GXSetTevOp((GXTevStageID)1, (GXTevMode)3);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
}

void SetupTextureEnvironment(void) {
    GXSetTevOp((GXTevStageID)0, (GXTevMode)3);
    GXSetTevOp((GXTevStageID)1, (GXTevMode)4);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)4, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevOp((GXTevStageID)2, (GXTevMode)0);
    GXSetTevAlphaOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)2, (GXTevAlphaArg)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevOp((GXTevStageID)3, (GXTevMode)4);
    GXSetTevAlphaOp((GXTevStageID)3, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)3, (GXTevAlphaArg)7, (GXTevAlphaArg)0, (GXTevAlphaArg)4, (GXTevAlphaArg)7);
}

void LoadGroundTexMatrices(void) {
    f32 a[2][4] = {0};
    a[0][0] = gBoneVectors[1].x;
    a[1][2] = gBoneVectors[1].y;
    f32 b[2][4] = {0};
    b[0][0] = gBoneVectors[2].x;
    b[1][2] = gBoneVectors[2].y;
    GXLoadTexMtxImm((const f32 (*)[4])(a), (u32)0x1E, (GXMtxType)1);
    GXLoadTexMtxImm((const f32 (*)[4])(b), (u32)0x21, (GXMtxType)1);
}

void fn_802DB58C(void) {
    f32 s = gBoneVectors[1].x;
    f32 m[2][4] = {{0.0f, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 0.0f, 0.5f}};
    m[0][0] = s;
    m[1][2] = s;
    GXLoadTexMtxImm((const f32 (*)[4])(m), (u32)0x1E, (GXMtxType)1);
}

void LoadGroundTexMatrix(void) {
    f32 m[2][4] = {{0.0f, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 0.0f, 0.5f}};
    m[0][0] = gGroundTexUvScale;
    m[1][2] = gGroundTexUvScale;
    GXLoadTexMtxImm((const f32 (*)[4])(m), (u32)0x1E, (GXMtxType)1);
}

int SetupGroundLayerStages(GXTex** layers, int mode) {
    GXTex** p = layers;
    int stage = 0;
    int map = 0;
    GXTex* t;
    for (int i = 0; i < gBoundGroundLayers; i++) {
        t = *p;
        int base = map;
        GXLoadTexObj((const GXTexObj*)&t->obj, (GXTexMapID)(map++));
        if (t->hasAlpha) {
            int amap = map;
            GXLoadTexObj((const GXTexObj*)&t->obj2, (GXTexMapID)(map++));
            GXSetTevOrder((GXTevStageID)(stage++), (GXTexCoordID)i, (GXTexMapID)amap, (GXChannelID)0xFF);
        }
        int s = stage++;
        GXSetTevOrder((GXTevStageID)s, (GXTexCoordID)i, (GXTexMapID)base, (GXChannelID)(GetGroundTevChannel(mode, i)));
        p++;
    }
    GXSetNumTexGens((u8)gBoundGroundLayers);
    return stage;
}

void SetupGroundTextureRendering(int mode) {
    if (gGroundTevDirty) {
        gGroundTevDirty = 0;
        SetupTextureAlphaTest();
        GXTex* layers[3];
        GetGroundLayerTextures(layers, mode);
        int stages = SetupGroundLayerStages(layers, mode);
        switch (mode) {
        case 0:
            fn_802DB394();
            break;
        case 1:
            SetupTextureEnvironment();
            break;
        case 2:
            GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
            GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)0xF, (GXTevColorArg)0xA, (GXTevColorArg)8, (GXTevColorArg)0xF);
            GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
            GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)5, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
            if (stages >= 2) {
                GXSetTevColorOp((GXTevStageID)1, (GXTevOp)8, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
                GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)4, (GXTevColorArg)8, (GXTevColorArg)5, (GXTevColorArg)0);
                GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
                GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
            }
            break;
        }
        GXSetNumTevStages((u8)stages);
        switch (mode) {
        case 0:
            GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)0, (u32)0x1E, (GXBool)0, (u32)0x7D);
            break;
        case 1:
            GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)0, (u32)0x24, (GXBool)0, (u32)0x7D);
            GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)0, (u32)0x1E, (GXBool)0, (u32)0x7D);
            GXSetTexCoordGen2((GXTexCoordID)2, (GXTexGenType)1, (GXTexGenSrc)0, (u32)0x24, (GXBool)0, (u32)0x7D);
            break;
        case 2:
            LoadGroundTexMatrix();
            GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)4, (u32)0x3C, (GXBool)0, (u32)0x7D);
            GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)0, (u32)0x1E, (GXBool)0, (u32)0x7D);
            break;
        }
        GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)5);
    }
}

void SetGroundLayerBlend(int first) {
    if (gGroundDepthPrepass) {
        return;
    }
    if (first) {
        GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)0, (GXLogicOp)5);
    } else {
        GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)1, (GXLogicOp)5);
    }
}

void SetupTextureMatrices(int prepass) {
    f32 a[2][4] = {{1.0f / 2048, 0.0f, 0.0f, 0.5f + 1.0f / 1024}, {0.0f, 0.0f, -1.0f / 2048, 0.5f - 1.0f / 1024}};
    GXLoadTexMtxImm((const f32 (*)[4])(a), (u32)0x24, (GXMtxType)1);
    f32 b[2][4] = {{1.0f / 2048, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 1.0f / 2048, 0.5f}};
    GXLoadTexMtxImm((const f32 (*)[4])(b), (u32)0x27, (GXMtxType)1);
    GXSetAlphaCompare((GXCompare)7, (u8)0, (GXAlphaOp)1, (GXCompare)7, (u8)0);
    LoadGroundTexMatrices();
    if (prepass == 0) {
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[0]->obj, (GXTexMapID)0);
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[1]->obj, (GXTexMapID)1);
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[2]->obj, (GXTexMapID)2);
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[2]->obj2, (GXTexMapID)3);
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[3]->obj, (GXTexMapID)4);
        SetupTextureGeneration();
    } else {
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[0]->obj, (GXTexMapID)0);
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[1]->obj, (GXTexMapID)1);
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[1]->obj2, (GXTexMapID)2);
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[2]->obj, (GXTexMapID)3);
        GXLoadTexObj((const GXTexObj*)&gGroundTextures[2]->obj2, (GXTexMapID)4);
        fn_802E0684();
        GXSetZMode((GXBool)0, (GXCompare)7, (GXBool)0);
    }
}

void SetupVertexAttributes(void* verts, int n) {
    if (gBoundGroundVerts != verts) {
        gBoundGroundVerts = verts;
        gBoundGroundVertCount = n;
        GXClearVtxDesc();
        GXSetVtxDesc((GXAttr)9, (GXAttrType)3);
        GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)9, (GXCompCnt)1, (GXCompType)4, (u8)0);
        GXSetArray((GXAttr)9, (const void*)verts, (u8)0xC);
        DCFlushRange((const void*)verts, (u32)(n * 0xC));
    }
}

void BindGroundStripVerts(void* verts, int n) {
    if (gBoundGroundVerts != verts) {
        gBoundGroundVerts = verts;
        gBoundGroundVertCount = n;
        GXClearVtxDesc();
        GXSetVtxDesc((GXAttr)9, (GXAttrType)3);
        GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)9, (GXCompCnt)1, (GXCompType)4, (u8)0);
        GXSetArray((GXAttr)9, (const void*)verts, (u8)0xC);
        DCFlushRange((const void*)verts, (u32)(n * 0xC));
    }
}

void BindGroundFanVerts(void* verts, int n) {
    if (gBoundGroundVerts != verts) {
        gBoundGroundVerts = verts;
        gBoundGroundVertCount = n;
        GXClearVtxDesc();
        GXSetVtxDesc((GXAttr)9, (GXAttrType)3);
        GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)9, (GXCompCnt)1, (GXCompType)4, (u8)0);
        GXSetArray((GXAttr)9, (const void*)verts, (u8)0xC);
        DCFlushRange((const void*)verts, (u32)(n * 0xC));
    }
}

void BeginGroundTextureState(void) {
    gBoundGroundVerts = 0;
    gBoundGroundVertCount = 0;
    gGroundTevDirty = 1;
    gLastGroundTevAlpha = -1;
    gGroundTextures[0] = GetBoundBaseTexture();
    gBoundGroundLayers = 1;
}

void ClearGroundVertexArray(void) {
    gBoundGroundVerts = 0;
    gBoundGroundVertCount = 0;
}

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

void BeginGroundDraw(void) {
    UseGxLightSet(0);
    DrawColVtxTriangles(0, 0, 0, 0);
    GXSetZMode((GXBool)1, (GXCompare)3, (GXBool)1);
    GXSetNumChans((u8)1);
    GXSetChanCtrl((GXChannelID)4, (GXBool)0, (GXColorSrc)1, (GXColorSrc)1, (GXLightID)0, (GXDiffuseFn)0, (GXAttnFn)2);
    gGroundDrawing = 1;
}

void EndGroundDraw(void) {
    ResetGxState();
    GXSetTevKAlphaSel((GXTevStageID)0, (GXTevKAlphaSel)0);
    gGroundDrawing = 0;
}

void BeginGroundMaterial(u8 prepass) {
    BeginGroundTextureState();
    gGroundDepthPrepass = prepass;
}

void EndGroundMaterial(void) {
    ClearGroundVertexArray();
    ResetTevSwapModes();
}

void DrawGroundFans(const u16* idx, int n) {
    while (n > 0) {
        u16 c = *idx++;
        GXBegin((GXPrimitive)0xA0, (GXVtxFmt)0, (u16)c);
        n -= c + 1;
        for (int i = 0; i < c; i++) {
            WGPIPE.us = *idx++;
        }
    }
}

void DrawGroundLayer(void* verts, int nverts, const u16* idx, int n, int first, int layer) {
    SetupTextureMatrices(gGroundDepthPrepass);
    SetGroundLayerBlend(first);
    SetupVertexAttributes(verts, nverts);
    DrawGroundFans(idx, n);
    if (gGroundDepthPrepass) {
        GXSetZMode((GXBool)1, (GXCompare)3, (GXBool)1);
        GXSetAlphaCompare((GXCompare)7, (u8)0, (GXAlphaOp)1, (GXCompare)7, (u8)0);
        GXSetColorUpdate((GXBool)0);
        DrawGroundFans(idx, n);
        GXSetColorUpdate((GXBool)1);
    }
}

void fn_802DC130(void) { BeginGroundTextureState(); }

void fn_802DC134(void) { ClearGroundVertexArray(); }

void DrawXLObjectFans(void* verts, int nverts, const u16* idx, int n) {
    SetupGroundTextureRendering(0);
    BindGroundFanVerts(verts, nverts);
    const u16* p = idx;
    int left = n;
    while (left > 0) {
        u16 c = *p++;
        GXBegin((GXPrimitive)0xA0, (GXVtxFmt)0, (u16)c);
        left -= c + 1;
        for (int i = 0; i < c; i++) {
            WGPIPE.us = *p++;
        }
    }
}

void fn_802DC278(void) { BeginGroundTextureState(); }

void fn_802DC27C(void) { ClearGroundVertexArray(); }

void DrawVertexStrip(void* verts, int nverts, const u16* idx, int n) {
    SetupGroundTextureRendering(1);
    BindGroundStripVerts(verts, nverts);
    const u16* p = idx;
    int left = n;
    while (left > 0) {
        u16 c = *p++;
        GXBegin((GXPrimitive)0xA0, (GXVtxFmt)0, (u16)c);
        left -= c + 1;
        for (int i = 0; i < c; i++) {
            WGPIPE.us = *p++;
        }
    }
}

void BeginOceanMaterial(s32 tex) {
    BeginGroundTextureState();
    fn_802DB58C();
    SetGroundLayerTexture(tex, 1);
    GXLoadTexObj((const GXTexObj*)&gGroundTextures[0]->obj, (GXTexMapID)0);
    GXLoadTexObj((const GXTexObj*)&gGroundTextures[1]->obj, (GXTexMapID)1);
    GXSetAlphaCompare((GXCompare)7, (u8)0, (GXAlphaOp)1, (GXCompare)7, (u8)0);
    SetupOceanTev();
}

void EndOceanMaterial(void) {
    ClearGroundVertexArray();
    EndOceanTev();
}

void DrawGroundFansAlpha(void* verts, int nverts, const u16* idx, int n) {
    SetupVertexAttributes(verts, nverts);
    f32 opacity = gBoneVectors[1].z;
    u8 a = MinI(MaxI(Round(255.0f * opacity), 0), 0xFF);
    if (a != gLastGroundTevAlpha) {
        GXColor c;
        c.a = a;
        c.b = 0xFF;
        c.g = 0xFF;
        c.r = 0xFF;
        gLastGroundTevAlpha = a;
        GXSetTevColor((GXTevRegID)1, (GXColor)c);
    }
    const u16* p = idx;
    int left = n;
    while (left > 0) {
        u16 c = *p++;
        GXBegin((GXPrimitive)0xA0, (GXVtxFmt)0, (u16)c);
        left -= c + 1;
        for (int i = 0; i < c; i++) {
            WGPIPE.us = *p++;
        }
    }
}

Surf* fn_802DC628(Surf* m) { return m; }

void SetCpuLightTexture(void) {
    GXTex* t = gGroundTextures[0];
    if (GXGetTexObjFmt((const GXTexObj*)&t->obj) != 6) {
        GamePanic("I only cpu-light from 8888 textures");
    }
    if (GXGetTexObjWidth((const GXTexObj*)&t->obj) != 0x200) {
        GamePanic("I only cpu-light from 512x512 textures");
    }
    gLightmapTexels = (u8*)GXGetTexObjData((const GXTexObj*)&t->obj) + 0x80000000;
}

u32 ReadGroundTexel(int x, int y) {
    u16* p = (u16*)(gLightmapTexels + ((x / 4) + (y / 4) * 128) * 64 + ((x % 4) + (y % 4) * 4) * 16 / 8);
#ifdef __MWERKS__
    return (p[0] << 16) | p[0x10];
#else  // PORT: the texel bytes are A R, then G B 32 bytes later, in any byte order
    const u8* b = (const u8*)p;
    return (u32)b[0] << 24 | b[1] << 16 | b[0x20] << 8 | b[0x21];
#endif
}

void BeginGroundModelBatch(Surf* model, s32 tex) {
    BeginGroundTextureState();
    gLastGroundModel = 0;
    SetGroundLayerTexture(tex, 1);
    InvertCameraMatrix();
    const GXTex* t = gGroundTextures[1];
    u8 hasAlpha = t->hasAlpha;
    gGroundModelBatching = fn_802DC628(model)->fmt == 0x1D ? 1 : 0;
    gGroundCpuLighting = GXGetTexObjWidth((const GXTexObj*)&gGroundTextures[0]->obj) == 0x200 ? 1 : 0;
    GXLoadTexObj((const GXTexObj*)&gGroundTextures[0]->obj, (GXTexMapID)0);
    GXLoadTexObj((const GXTexObj*)&t->obj, (GXTexMapID)1);
    if (hasAlpha) {
        GXLoadTexObj((const GXTexObj*)&t->obj2, (GXTexMapID)2);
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
                SetupTextureStage();
            }
            SetCpuLightTexture();
        } else if (hasAlpha) {
            SetupGroundAlphaTev();
        } else {
            SetupGroundTev();
        }
        gGroundTwoPass = (t->flags >> 3) & 1;
    }
    GXSetAlphaCompare((GXCompare)4, (u8)t->alphaRef, (GXAlphaOp)1, (GXCompare)0, (u8)0);
    gGxAlphaRef = t->alphaRef;
    gGroundModelBatch.list.count = 0;
    gGroundModelBatch.model = 0;
    gGroundModelBatch.pending = 1;
    GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)5);
}

struct BatchUV {
    f32 u, v;
};

static inline void FlushBatch(void) {
    u32* colors = (u32*)AllocDynData(0x28);
    BatchUV* uvs = (BatchUV*)AllocDynData(0x50);
    if (colors && uvs) {
        if (gGroundModelBatch.pending) {
            fn_802D6B54(gGroundModelBatch.model);
        }
        Surf* m = fn_802DC628(gGroundModelBatch.model);
        int n = gGroundModelBatch.list.count;
        int i;
        for (i = 0; i < n; i++) {
            Inst* e = &gGroundModelBatch.list.data[i];
            u8 a = 255.0f * e->alpha;
            colors[i] = 0xFFFFFF00 | (u8)MinI(MaxI(a, 0), 0xFF);
            uvs[i].u = 0.5f + e->xf.m[9] / 2048.0f;
            uvs[i].v = 0.5f + e->xf.m[11] / 2048.0f;
            LoadGxPositionMatrix(e, i);
        }
        if (i < 10) {
            f32 zero[3][4];
            PSMTXScale((f32 (*)[4])(zero), 0.0f, 0.0f, 0.0f);
            for (; i < 10; i++) {
                GXLoadPosMtxImm((const f32 (*)[4])(zero), (u32)(i * 3));
            }
        }
        if (gGroundModelBatch.pending) {
            GXSetArray((GXAttr)9, (const void*)m->verts, (u8)0xC);
            GXSetArray((GXAttr)0xD, (const void*)m->uv, (u8)4);
        }
        GXSetArray((GXAttr)0xB, (const void*)colors, (u8)4);
        GXSetArray((GXAttr)0xE, (const void*)uvs, (u8)8);
        GXCallDisplayList((void*)m->dl, (u32)m->dlSize);
        gGroundModelBatch.pending = 0;
    }
    gGroundModelBatch.list.count = 0;
    gGroundModelBatch.model = 0;
}

void EndGroundModelBatch(void) {
    if (gGroundModelBatch.list.count > 0) {
        FlushBatch();
    }
    SetGroundLayerTexture(-1, 1);
    ClearGroundVertexArray();
}

void DrawGroundModel(Surf* model, const GXf* xf, f32 alpha) {
    if (gGroundModelBatching) {
        gGroundModelBatch.model = model;
        Inst* e = &gGroundModelBatch.list.data[gGroundModelBatch.list.count++];
        e->xf = *xf;
        e->alpha = alpha;
        if (gGroundModelBatch.list.count + 1 > gGroundModelBatch.list.cap) {
            FlushBatch();
        }
        return;
    }
    if (gGroundCpuLighting) {
        int a = MinI(MaxI(Round(255.0f * alpha), 0), 0xFF);
        u32 c = ReadGroundTexel((int)xf->m[9] / 4 + 0x100, (int)xf->m[11] / 4 + 0x100);
        GXColor k;
        k.r = c >> 16;
        k.g = c >> 8;
        k.b = c;
        k.a = a;
        GXSetTevKColor((GXTevKColorID)1, (GXColor)k);
    } else {
        f32 m[2][4];
        m[0][0] = 0.0f;
        m[0][1] = 0.0f;
        m[0][2] = 0.0f;
        m[0][3] = 0.5f + xf->m[9] / 2048.0f;
        m[1][0] = 0.0f;
        m[1][1] = 0.0f;
        m[1][2] = 0.0f;
        m[1][3] = 0.5f + xf->m[11] / 2048.0f;
        LoadTextureMatrix(0, m);
        u8 a = MinI(MaxI(Round(255.0f * alpha), 0), 0xFF);
        if (a != gLastGroundTevAlpha) {
            GXColor k;
            k.a = a;
            k.r = k.g = k.b = 0xFF;
            GXSetTevKColor((GXTevKColorID)1, (GXColor)k);
        }
    }
    fn_802D2F70(xf);
    if (gLastGroundModel != model) {
        gLastGroundModel = model;
        if (gGroundTwoPass) {
            fn_802D6B7C(model);
        } else {
            fn_802D6B78(model);
        }
    } else if (gGroundTwoPass) {
        SetAlphaPassState(0);
        GXCallDisplayList((void*)model->dl, (u32)model->dlSize);
        SetAlphaPassState(1);
        GXCallDisplayList((void*)model->dl, (u32)model->dlSize);
    } else {
        GXCallDisplayList((void*)model->dl, (u32)model->dlSize);
    }
}

static inline f32 Log2(f32 x) { return log2(x); }

void fn_802DCFCC(void* ctx, s32 ind, f32 scale, f32 uvScale, s32 tex, u32) {
    gGroundTexUvScale = uvScale;
    BeginGroundTextureState();
    if (tex != -2) {
        SetGroundLayerTexture(tex, 1);
    }
    SetupGroundTextureRendering(2);
    if (ind != -2) {
        gWaterRippleOn = 1;
        f32 size = 5.0f * scale;
        f32 l = Log2(size);
        f32 d = Log2(128.0f) - l;
        f32 e = ceil(0.1f + (f32)__fabs(d));
        f32 sign = d > 0.0f ? 1.0f : -1.0f;
        int s = sign * e;
        s = MinI(MaxI(s, -46), 17);
        f32 p = pow(2.0, (f32)s);
        f32 amt = (size / 128.0f) / p;
        SetIndirectTexture(GetGxTexture(ind), amt, amt, s);
        GXSetNumIndStages((u8)1);
        GXSetTevIndirect((GXTevStageID)0, (GXIndTexStageID)0, (GXIndTexFormat)0, (GXIndTexBiasSel)3, (GXIndTexMtxID)1, (GXIndTexWrap)0, (GXIndTexWrap)0, (GXBool)0, (GXBool)0, (GXIndTexAlphaSel)0);
        GXSetIndTexOrder((GXIndTexStageID)0, (GXTexCoordID)gBoundGroundLayers, (GXTexMapID)2);
        GXSetNumTexGens((u8)(gBoundGroundLayers + 1));
        GXSetTexCoordGen2((GXTexCoordID)gBoundGroundLayers, (GXTexGenType)1, (GXTexGenSrc)0, (u32)0x24, (GXBool)0, (u32)0x7D);
    }
    GXClearVtxDesc();
    GXSetVtxDesc((GXAttr)9, (GXAttrType)3);
    GXSetVtxDesc((GXAttr)0xB, (GXAttrType)3);
    GXSetVtxDesc((GXAttr)0xD, (GXAttrType)3);
    GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)9, (GXCompCnt)1, (GXCompType)4, (u8)0);
    GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)0xB, (GXCompCnt)1, (GXCompType)5, (u8)0);
    GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)0xD, (GXCompCnt)1, (GXCompType)4, (u8)0);
    GXColor c;
    c.r = 0xC0;
    c.g = 0xC0;
    c.b = 0xC0;
    c.a = 0x14;
    GXSetTevColor((GXTevRegID)2, (GXColor)c);
}

void EndWaterMaterial(void) {
    if (gWaterRippleOn) {
        ClearIndirectTexture();
        gWaterRippleOn = 0;
    }
    ClearGroundVertexArray();
    SetGroundLayerTexture(-1, 1);
    GXSetNumIndStages((u8)0);
    GXSetTevDirect((GXTevStageID)0);
}

void DrawWaterGeometry(WVert* verts, int n, const u16* idx, int count) {
    GXSetArray((GXAttr)9, (const void*)&verts->pos, (u8)sizeof(WVert));
    GXSetArray((GXAttr)0xB, (const void*)&verts->color, (u8)sizeof(WVert));
    GXSetArray((GXAttr)0xD, (const void*)&verts->u, (u8)sizeof(WVert));
    DCFlushRange((const void*)verts, (u32)(n * sizeof(WVert)));
    GXBegin((GXPrimitive)0x90, (GXVtxFmt)0, (u16)count);
    for (int i = 0; i < count; i++) {
        u16 k = idx[i];
        WGPIPE.us = k;
        WGPIPE.us = k;
        WGPIPE.us = k;
    }
}

void* fn_802DD42C(u32 size) { return AllocDynData(size); }

}  // extern "C"
