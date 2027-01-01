// The screen edges streak during boost. DrawWorld calls DrawGlare with one view only, in Excite Race,
// Challenge, Tutorial and replays. Versus sets up two areas for split screen but skips the effect then.
// 1. A truck's rumble level rises while on the gas and boosting, then falls. cammgr.cpp gives it to the race
//    camera, the crash view and the replay's up and down views, less as the view turns across the truck.
//    The replay's left and right views and the finish line swing get none. Pausing sets camera rumble to zero.
// 2. world.cpp passes that rumble as glare power. Above 0.01, draw five passes. Each copies the current frame
//    at half width and height into the same RGB565 texture, so the next pass includes the last one's streaks.
// 3. Each pass doubles the texture inset. The outer band blends the copy over the screen and fades inward
//    to a clear centre. A view count change resets the areas and power.
// Talks to: world, vidsetup, gx, tevbink.
#include "game/tev.h"
#include "game/mem.h"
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
#include "game/glare.h"
#include <revolution/GX/GXHardware.h>




struct BlurTex {
    // InitializeBlurTexture asks for a half-size RGB565 texture. It starts
    // with linear filtering and no valid image.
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
        GXInitTexObj(&obj, data, w, h, GX_TF_RGB565, GX_CLAMP, GX_CLAMP, GX_FALSE);
        GXInitTexObjFilter(&obj, GX_LINEAR, GX_LINEAR);
        valid = 0;
    }
    GXTexObj obj;  // offset 0x0
    u8 pad20[0x20];
    // The RGB565 copy of the screen.
    u8* data;      // offset 0x40
    // Size of the copy: half the frame buffer each way.
    s32 w;         // offset 0x44
    s32 h;         // offset 0x48
    // 1 for half size; GXSetTexCopyDst takes it as its mipmap flag, which shrinks the copy by 2.
    u8 mip;        // offset 0x4C
    u8 valid;      // offset 0x4D: 0 at setup and in InitGlareStreaks, 1 after each copy; nothing reads it
    u8 pad4E[2];
};

struct Streak {
    // The area's screen rectangle, x -1 (left) to 1.
    f32 x0, x1;    // offset 0x0
    // y0 is the top edge and y1 the bottom, 1 to -1.
    f32 y0, y1;    // offset 0x8
    // The matching part of the screen copy, 0 to 1.
    f32 u0, u1;    // offset 0x10
    f32 v0, v1;    // offset 0x18
    // Glare strength (alpha 127.5 * power); nothing is drawn until some area is above 0.01.
    f32 power;     // offset 0x20
};

struct Streaks {
    // Starts with no active streaks. World setup sets the count to one and later adjusts it for view changes.
    Streaks(void) { count = 0; }
    // One per screen area: whole screen, halves or quadrants (InitGlareStreaks); DrawGlare runs only with one view.
    Streak s[4];   // offset 0x0
    // Areas in use.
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

// Allocates the half-size RGB565 texture for the render mode's frame width and EFB height.
void InitializeBlurTexture(void) {
    GXRenderModeObj* render_mode = GetGxRenderMode();
    gBlurWidth = render_mode->fbWidth;
    gBlurHeight = render_mode->efbHeight;
    gBlurTexture = new ("blur_tex") BlurTex(gBlurWidth, gBlurHeight, 1);
}

// Frees the blur image and texture for CleanupGraphicsAndDisplay and clears the global pointer.
void ClearBlurTexture(void) {
    BlurTex* t = gBlurTexture;
    if (t) {
        delete[] t->data;
        delete t;
    }
    gBlurTexture = 0;
}

// Set up the full screen or two halves with power zero. Unused: the three- and four-view layouts.
void InitGlareStreaks(int n) {
    gGlareStreaks.count = n;
    int i;
    Streak* streak;
    int count;
    streak = gGlareStreaks.s;
    // Assign horizontal screen/UV bounds (full width for 1-2 views, left/right halves for 3-4 views).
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
        // Assign vertical screen/UV bounds (full height for 1 view, top/bottom halves otherwise) and zero power.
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

// Stores the view's camera rumble as glare power. The single-view glare draw tests for power above 0.01.
void SetGlarePower(int i, f32 power) { gGlareStreaks.s[i].power = power; }

// Unused: the jump camera has no points to activate it. This hook is empty.
void SetGlareForJumpCam(void) {}

void SetupGlareDraw(void);
void EndGlare(void);
void DrawLightStreakEffect(Streak* s, int pass, f32 scale, f32 k);

// DrawGlare starts its passes only if a streak has power above 0.01.
static inline int AnyGlare(void) {
    for (int i = 0; i < gGlareStreaks.count; i++) {
        if (gGlareStreaks.s[i].power > 0.01f) {
            return 1;
        }
    }
    return 0;
}

// Above 0.01 power, copy and redraw five times with inset scales 1, 2, 4, 8 and 16.
void DrawGlare(void) {
    BlurTex* t;
    int j;
    Streak* streak;
    if (AnyGlare()) {
        SetupGlareDraw();
        for (int pass = 0; pass < 5; pass++) {
            t = gBlurTexture;
            GXSetTexCopySrc(0, 0, gBlurWidth, gBlurHeight);
            GXSetTexCopyDst(t->w, t->h, GX_TF_RGB565, t->mip);
            GXCopyTex(t->data, GX_FALSE);
            t->valid = 1;
            GXLoadTexObj(&gBlurTexture->obj, GX_TEXMAP0);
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

// Draws one light streak as a framed quad in one 24-vertex strip: a lit outer band, a ring fading inside it to
// alpha 0, and an alpha-0 center. pass is not read.
void DrawLightStreakEffect(Streak* s, int pass, f32 scale, f32 k) {
    f32 powerv = s->power;
    int alpha = (int)(k * (255.0f * powerv));
    u32 color = ClampByte(alpha) | 0xFFFFFF00;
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
    GXSetArray(GX_VA_POS, buf, 0x18);
    GXSetArray(GX_VA_TEX0, &buf->u, 0x18);
    GXSetArray(GX_VA_CLR0, &buf->color, 0x18);
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 0x18);
    for (int i = 0; i < n; ++i) {
        WGPIPE.uc = i;
        WGPIPE.uc = i;
        WGPIPE.uc = i;
    }
}

// Stops processing glare streaks at world teardown by setting the active count to zero.
void ClearGlareStreaks(void) { gGlareStreaks.count = 0; }

// Sets the drawing state for the glare quads: indexed position, texture and color vertices, a viewport of the frame
// size, an orthographic projection, vertex colors, no depth test or write, and the alpha test for alpha above 0.
void SetupGlareDraw(void) {
    GXVtxDescList desc[4] = {{GX_VA_POS, GX_INDEX8}, {GX_VA_TEX0, GX_INDEX8}, {GX_VA_CLR0, GX_INDEX8}, {GX_VA_NULL, GX_NONE}};
    GXClearVtxDesc();
    GXSetVtxDescv(desc);
    GXVtxAttrFmtList fmt[4] = {{GX_VA_POS, GX_POS_XYZ, GX_F32, 0}, {GX_VA_TEX0, GX_TEX_ST, GX_F32, 0}, {GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0}, {GX_VA_NULL, (GXCompCnt)0, (GXCompType)0, 0}};
    GXSetVtxAttrFmtv(GX_VTXFMT0, fmt);
    GXSetViewport(0.0f, 0.0f, gBlurWidth, gBlurHeight, 0.0f, 1.0f);
    f32 proj[4][4] = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, -0.5f},
                      {0.0f, 0.0f, 0.0f, 1.0f}};
    GXSetProjection(proj, GX_ORTHOGRAPHIC);
    Mtx m = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}};
    GXLoadPosMtxImm(m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    SetupGlareTev();
    GXSetColorUpdate(GX_TRUE);
    GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0xFF);
}

// Ends the glare TEV setup before resetting GX state.
void EndGlare(void) {
    EndGlareTev();
    ResetGxState();
}
