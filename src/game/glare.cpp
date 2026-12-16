// Screen glare (0x802DD4FC-0x802DEAC4): copies the frame into a half-size "blur_tex", then redraws it
// as up to four soft-edged quads (one per screen quadrant or half) at growing scales over five passes
// to make the bloom/glare streaks. Names are guesses apart from the strings.
// Talks to: gx, tevbink (texture environment setup).
#include "game/common.h"
#include "revolution/MTX.h"
#include "game/gx.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include <revolution/GX/GXTypes.h>
#include <revolution/GX/GXAttr.h>
#include <revolution/GX/GXFrameBuf.h>
#include <revolution/GX/GXGeometry.h>
#include <revolution/GX/GXLight.h>
#include <revolution/GX/GXPixel.h>
#include <revolution/GX/GXTev.h>
#include <revolution/GX/GXTexture.h>
#include <revolution/GX/GXTransform.h>

extern "C" {
GXRenderModeObj* GetGxRenderMode(void);
void SetupTextureStage0(void);
void EndGlareTev(void);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void operator delete(void* p);
void operator delete[](void* p);

#define WGPIPE (*(volatile u8*)0xCC008000)

struct BlurTex {
    BlurTex(int fw, int fh, u8 half) {
        mip = half;
        if (mip) {
            w = fw / 2;
            h = fh / 2;
        } else {
            w = fw;
            h = fh;
        }
        data = new ("gc_texture") u8[h * (w * 2)];
        GXInitTexObj(&obj, data, w, h, (GXTexFmt)4, (GXTexWrapMode)0, (GXTexWrapMode)0, (GXBool)0);
        GXInitTexObjFilter(&obj, (GXTexFilter)1, (GXTexFilter)1);
        valid = 0;
    }
    GXTexObj obj;  // offset 0x0
    u8 pad20[0x20];
    u8* data;      // offset 0x40
    s32 w;         // offset 0x44
    s32 h;         // offset 0x48
    u8 mip;        // offset 0x4C
    u8 valid;      // offset 0x4D
    u8 pad4E[2];
};

struct Streak {
    f32 x0, x1;    // offset 0x0
    f32 y0, y1;    // offset 0x8
    f32 u0, u1;    // offset 0x10
    f32 v0, v1;    // offset 0x18
    f32 power;     // offset 0x20
};

struct Streaks {
    Streaks(void) { count = 0; }
    Streak s[4];   // offset 0x0
    s32 count;     // offset 0x90
    u8 pad94[0xC];
};

struct GVtx {
    f32 x, y, z;  // offset 0x0
    f32 u, v;     // offset 0xC
    u32 color;    // offset 0x14
};

s32 gBlurWidth;  // frame width
s32 gBlurHeight;  // frame height
BlurTex* gBlurTexture;
Streaks gGlareStreaks;

extern "C" {

void InitializeBlurTexture(void) {
    GXRenderModeObj* render_mode = GetGxRenderMode();
    gBlurWidth = render_mode->fbWidth;
    gBlurHeight = render_mode->efbHeight;
    gBlurTexture = new ("blur_tex") BlurTex(gBlurWidth, gBlurHeight, 1);
}

void ClearBlurTexture(void) {
    BlurTex* t = gBlurTexture;
    if (t) {
        delete[] t->data;
        delete t;
    }
    gBlurTexture = 0;
}

void InitGlareStreaks(int n) {
    gGlareStreaks.count = n;
    int i;
    Streak* streak;
    int count;
    streak = gGlareStreaks.s;
    for (i = 0; i < (count = gGlareStreaks.count); i++) {
        if (count < 3) {
            streak->x0 = -1.0f;
            streak->x1 = 1.0f;
            streak->u0 = 0.0f;
            streak->u1 = 1.0f;
        } else if (i % 2 == 0) {
            streak->x0 = -1.0f;
            streak->x1 = 0.0f;
            streak->u0 = 0.0f;
            streak->u1 = 0.5f;
        } else {
            streak->x0 = 0.0f;
            streak->x1 = 1.0f;
            streak->u0 = 0.5f;
            streak->u1 = 1.0f;
        }
        if (count == 1) {
            streak->y0 = 1.0f;
            streak->y1 = -1.0f;
            streak->v0 = 0.0f;
            streak->v1 = 1.0f;
        } else if (i < (count + 1) / 2) {
            streak->y0 = 1.0f;
            streak->y1 = 0.0f;
            streak->v0 = 0.0f;
            streak->v1 = 0.5f;
        } else {
            streak->y0 = 0.0f;
            streak->y1 = -1.0f;
            streak->v0 = 0.5f;
            streak->v1 = 1.0f;
        }
        streak->power = 0.0f;
        streak++;
    }
    gBlurTexture->valid = 0;
}

void SetGlarePower(int i, f32 power) { gGlareStreaks.s[i].power = power; }

void fn_802DD750(void) {}

void SetupGlareDraw(void);
void EndGlare(void);
void DrawLightStreakEffect(Streak* s, int pass, f32 scale, f32 k);

static inline int AnyGlare(void) {
    for (int i = 0; i < gGlareStreaks.count; i++) {
        if (gGlareStreaks.s[i].power > 0.01f) {
            return 1;
        }
    }
    return 0;
}

void DrawGlare(void) {
    BlurTex* t;
    int j;
    Streak* streak;
    if (AnyGlare()) {
        SetupGlareDraw();
        for (int pass = 0; pass < 5; pass++) {
            t = gBlurTexture;
            GXSetTexCopySrc(0, 0, gBlurWidth, gBlurHeight);
            GXSetTexCopyDst(t->w, t->h, (GXTexFmt)4, (GXBool)t->mip);
            GXCopyTex(t->data, (GXBool)0);
            t->valid = 1;
            GXLoadTexObj(&gBlurTexture->obj, (GXTexMapID)0);
            streak = gGlareStreaks.s;
            for (j = 0; j < gGlareStreaks.count; j++) {
                DrawLightStreakEffect(streak, pass, 1 << pass, 0.5f);
                streak++;
            }
        }
        EndGlare();
    }
}

// One vertex of a streak quad: position and texture coordinate at fraction (fx, fy) of the streak,
// with the texture inset by (du, dv).
static inline void GlareVtx(GVtx* buf, int* n, Streak* s, f32 fx, f32 fy, u32 color, f32 du, f32 dv) {
    GVtx* vertex = &buf[(*n)++];
    vertex->x = Lerp(s->x0, s->x1, fx);
    vertex->y = Lerp(s->y0, s->y1, fy);
    vertex->z = 0.5f;
    vertex->u = Lerp(s->u0 + du, s->u1 - du, fx);
    vertex->v = Lerp(s->v0 + dv, s->v1 - dv, fy);
    vertex->color = color;
}

// Draws one light streak as a framed quad: an outer ring (lit at the edge, faded inside) as a strip.
void DrawLightStreakEffect(Streak* s, int pass, f32 scale, f32 k) {
    f32 powerv = s->power;
    int alpha = (int)(k * (255.0f * powerv));
    alpha = alpha > 0 ? alpha : 0;
    u32 color = (alpha < 0xFF ? alpha : 0xFF) | 0xFFFFFF00;
    f32 du = (0.01f * (0.5f * (scale * (s->u1 - s->u0)))) / 1.01f;
    f32 dv = (0.01f * (0.5f * (scale * (s->v1 - s->v0)))) / 1.01f;
    int n = 0;
    GVtx* buf = (GVtx*)AllocDynData(0x240);
    GlareVtx(buf, &n, s, 0.0f, 0.0f, color, du, dv);
    GlareVtx(buf, &n, s, 0.09f, 0.09f, color, du, dv);
    GlareVtx(buf, &n, s, 0.0f, 1.0f, color, du, dv);
    GlareVtx(buf, &n, s, 0.09f, 0.97f, color, du, dv);
    GlareVtx(buf, &n, s, 1.0f, 1.0f, color, du, dv);
    GlareVtx(buf, &n, s, 1.0f - 0.09f, 0.97f, color, du, dv);
    GlareVtx(buf, &n, s, 1.0f, 0.0f, color, du, dv);
    GlareVtx(buf, &n, s, 1.0f - 0.09f, 0.09f, color, du, dv);
    GlareVtx(buf, &n, s, 0.0f, 0.0f, color, du, dv);
    GlareVtx(buf, &n, s, 0.09f, 0.09f, color, du, dv);
    GlareVtx(buf, &n, s, 0.09f, 0.09f, color, du, dv);
    GlareVtx(buf, &n, s, 0.3f, 0.3f, 0, du, dv);
    GlareVtx(buf, &n, s, 0.09f, 0.97f, color, du, dv);
    GlareVtx(buf, &n, s, 0.3f, 0.9f, 0, du, dv);
    GlareVtx(buf, &n, s, 1.0f - 0.09f, 0.97f, color, du, dv);
    GlareVtx(buf, &n, s, 0.7f, 0.9f, 0, du, dv);
    GlareVtx(buf, &n, s, 1.0f - 0.09f, 0.09f, color, du, dv);
    GlareVtx(buf, &n, s, 0.7f, 0.3f, 0, du, dv);
    GlareVtx(buf, &n, s, 0.09f, 0.09f, color, du, dv);
    GlareVtx(buf, &n, s, 0.3f, 0.3f, 0, du, dv);
    GlareVtx(buf, &n, s, 0.3f, 0.3f, 0, du, dv);
    GlareVtx(buf, &n, s, 0.3f, 0.9f, 0, du, dv);
    GlareVtx(buf, &n, s, 0.7f, 0.3f, 0, du, dv);
    GlareVtx(buf, &n, s, 0.7f, 0.9f, 0, du, dv);
    GXSetArray((GXAttr)9, buf, 0x18);
    GXSetArray((GXAttr)0xD, &buf->u, 0x18);
    GXSetArray((GXAttr)0xB, &buf->color, 0x18);
    GXBegin((GXPrimitive)0x98, (GXVtxFmt)0, 0x18);
    for (int i = 0; i < n; ++i) {
        WGPIPE = i;
        WGPIPE = i;
        WGPIPE = i;
    }
}

void ClearGlareStreaks(void) { gGlareStreaks.count = 0; }

void SetupGlareDraw(void) {
    GXVtxDescList desc[4] = {{(GXAttr)9, (GXAttrType)2}, {(GXAttr)0xD, (GXAttrType)2}, {(GXAttr)0xB, (GXAttrType)2}, {(GXAttr)0xFF, (GXAttrType)0}};
    GXClearVtxDesc();
    GXSetVtxDescv(desc);
    GXVtxAttrFmtList fmt[4] = {{(GXAttr)9, (GXCompCnt)1, (GXCompType)4, 0}, {(GXAttr)0xD, (GXCompCnt)1, (GXCompType)4, 0}, {(GXAttr)0xB, (GXCompCnt)1, (GXCompType)5, 0}, {(GXAttr)0xFF, (GXCompCnt)0, (GXCompType)0, 0}};
    GXSetVtxAttrFmtv((GXVtxFmt)0, fmt);
    GXSetViewport(0.0f, 0.0f, gBlurWidth, gBlurHeight, 0.0f, 1.0f);
    f32 proj[4][4] = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, -0.5f},
                      {0.0f, 0.0f, 0.0f, 1.0f}};
    GXSetProjection(proj, (GXProjectionType)1);
    Mtx m = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}};
    GXLoadPosMtxImm(m, 0);
    GXSetCurrentMtx(0);
    GXSetNumChans(1);
    GXSetChanCtrl((GXChannelID)4, (GXBool)0, (GXColorSrc)1, (GXColorSrc)1, (GXLightID)0, (GXDiffuseFn)0, (GXAttnFn)2);
    GXSetChanCtrl((GXChannelID)5, (GXBool)0, (GXColorSrc)1, (GXColorSrc)1, (GXLightID)0, (GXDiffuseFn)0, (GXAttnFn)2);
    SetupTextureStage0();
    GXSetColorUpdate((GXBool)1);
    GXSetZMode((GXBool)0, (GXCompare)7, (GXBool)0);
    GXSetAlphaCompare((GXCompare)4, 0, (GXAlphaOp)0, (GXCompare)7, 0xFF);
}

void EndGlare(void) {
    EndGlareTev();
    ResetGxState();
}

}  // extern "C"
