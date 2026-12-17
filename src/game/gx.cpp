// GX driver core (0x802CE9FC-0x802D3F34, "gx.cpp"): video and GX init/shutdown, the render mode choice,
// the per-frame begin/end (dynamic frame memory, draw sync, hang watchdog, display copy), lazy state
// (z/blend/alpha flags, fog, lights, projection, viewport, camera and texture-matrix uploads), the
// texture-environment presets, region screenshots, visibility (z peek) tests and a couple of debug
// helpers. Names are guesses apart from the strings.
// Talks to: kernel, drsurf, drtex, tevbink, discerr; called by mrender and vidsetup.
#include "game/bonemgr.h"
#include "game/bg.h"
#include "game/drsurf.h"
#include "game/tev.h"
#include "game/drtex.h"
#include "game/homebtn.h"
#include "game/vidsetup.h"
#include "game/valmatrix_mul.h"
#include <stdio.h>

#include <string.h>
#include "game/common.h"
#include "revolution/MTX.h"
#include "game/file.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/texstate.h"
#include <revolution/GX/GXTypes.h>
#include <revolution/GX/GXAttr.h>
#include <revolution/GX/GXBump.h>
#include <revolution/GX/GXFifo.h>
#include <revolution/GX/GXFrameBuf.h>
#include <revolution/GX/GXGeometry.h>
#include <revolution/GX/GXInit.h>
#include <revolution/GX/GXLight.h>
#include <revolution/GX/GXMisc.h>
#include <revolution/GX/GXPixel.h>
#include <revolution/GX/GXTev.h>
#include <revolution/GX/GXTexture.h>
#include <revolution/GX/GXTransform.h>
#include <revolution/MTX/mtx.h>
#include <revolution/MTX/mtx44.h>
#include <revolution/MTX/vec.h>
#include <revolution/OS/OSCache.h>
#include <revolution/OS/OSError.h>
#include <revolution/VI/vi.h>
#include "game/math_types.h"
#include "game/plainvec.h"
#include "macros.h"
#include "game/mathutil.h"
#include "game/byteswap.h"
#include <math.h>
#include "game/unk_80127398.h"
#include "game/mrender.h"
#include "game/discerr.h"

// GXColor: the SDK's.

// GXTexObj: the SDK's.

// GXLightObj: the SDK's.

// GXFifoObj: the SDK's.

// GXRenderModeObj: the SDK's.

extern "C" {
int memcmp(const void* a, const void* b, size_t n);
f32 __cvt_sll_flt(s64 v);
u32 __cvt_fp2unsigned(f64 v);

int IsProgressiveMode(void);
void InitializeRomFont(void);
void FreeRomFont(void);
void RenderLoadingScreen(void);
void InitializeBlurTexture(void);
void ClearBlurTexture(void);

extern GXRenderModeObj GXNtsc480IntDf;
extern GXRenderModeObj GXNtsc480Prog;
extern GXRenderModeObj GXPal528IntDf;
extern GXRenderModeObj GXEurgb60Hz480IntDf;
extern GXRenderModeObj GXMpal480IntDf;
void GXSetGPMetric(int a, int b);
// GXCompare: the SDK's.
// GXFogType: the SDK's.
}


union WGPipe {
    u8 uc;
    u16 us;
    u32 u;
    f32 f;
};

#define WGPIPE (*(volatile WGPipe*)0xCC008000)

struct Capture {
    u8 pending;     // offset 0x0
    u8 active;      // offset 0x1
    u8 pad2[2];
    s32 x;          // offset 0x4
    s32 y;          // offset 0x8
    s32 w;          // offset 0xC
    s32 h;          // offset 0x10
    u16 data[0x2000];  // offset 0x14
};

struct XFB {
    u16* buf;  // offset 0x0
    u16* cur;  // offset 0x4
    s32 w;     // offset 0x8
    s32 h;     // offset 0xC
    s32 bpp;   // offset 0x10
    u8 hold;   // offset 0x14
    u8 pad15[3];
};

struct Proj {
    u8 dirty;      // offset 0x0
    u8 vpDirty;    // offset 0x1
    u8 pad2[2];
    f32 nearZ;     // offset 0x4
    f32 farZ;      // offset 0x8
    f32 fovy;      // offset 0xC
    f32 tanHalf;   // offset 0x10
    f32 zoom;      // offset 0x14
    f32 aspect;    // offset 0x18
    s32 vx;        // offset 0x1C
    s32 vy;        // offset 0x20
    s32 vw;        // offset 0x24
    s32 vh;        // offset 0x28
    u8 overlayZ;   // offset 0x2C
    u8 overlayC;   // offset 0x2D
    GXColor overlay;  // offset 0x2E
    u8 pad32[6];
};

struct Fog {
    u8 range;      // offset 0x0
    GXColor color; // offset 0x1
    u8 pad5[3];
    f32 start;     // offset 0x8
    f32 end;       // offset 0xC
    f32 depth;     // offset 0x10
    f32 nearZ;     // offset 0x14
    f32 farZ;      // offset 0x18
    u8 dirty;      // offset 0x1C
    u8 pad1D[3];
};

// The light as AddLightSet saves it, copied as one. Name unproven.
struct LightState {
    GXColor color;  // offset 0x0
    GXColor amb;    // offset 0x4
    u8 alpha;       // offset 0x8
    V3 dir;         // offset 0xC
    f32 scale;      // offset 0x18
};

// Unit-local (port ODR: other units define a different Light).
namespace {
struct Light {
    LightState state;  // offset 0x0
    GXLightObj obj; // offset 0x1C
    u8 dirty;       // offset 0x5C
    u8 pad5D[3];
};
}  // namespace

struct GXLightSet {
    GXLightSet(void);
    ValMatrix view;      // offset 0x0
    LightState light;    // offset 0x30
};

struct ShotBuf {
    void* buf;      // offset 0x0
    GXTexObj obj;   // offset 0x4
    u8 pad24[0x20];
};

struct VisTest {
    s32 x;      // offset 0x0
    s32 y;      // offset 0x4
    u32 z;      // offset 0x8
    u8 used;    // offset 0xC
    u8 hit;     // offset 0xD
    u8 padE[2];
    f32 rate;   // offset 0x10
    f32 vis;    // offset 0x14
};

struct VisTests {
    VisTest tests[0x40];   // offset 0x0
    VisTest* queue[0x40];  // offset 0x600
    s32 count;             // offset 0x700
};

struct PointLight {
    PointLight(void) {}
    V3 pos;         // offset 0x0
    GXColor color;  // offset 0xC
    f32 radius;     // offset 0x10
};

extern u8 gBoneWordsChanged;
extern GXTex* gBoundEnvMap;
extern GXTex* gBoundLightmapTex;
#include "game/gxtex.h"
extern GXTex* gRenderTargetTex;  // drtex.cpp's render target (null when drawing to the frame buffer)
extern volatile u8 gGxFrameInProgress;
extern u32 gBoneWords[4];

f32 gGxPositionMatrix[4][4];      // loaded position matrix
ValMatrix gGxModelMatrix;           // view
ValMatrix gGxCamera;           // camera
V3 gGxCameraSide;             // camera side axis
TexState gGxTexState;
Capture gGxBlink;
GXRenderModeObj gOverscanRenderMode;
XFB gExternalFrameBuffer;
Proj gGxViewSetup;
Fog gGxFog;
Light gGxLight;
char gScreenshotName[0x100];    // screenshot name
TexState gGxAppliedTexState;
ShotBuf gShadowAlphaBuffer;
VisTests gVisTests;

struct GPMetric {
    s32 id;
    const char* name;
    s32 metric;
    const char* unit;
    s32 kind;
};

f32 gDMALastDrawTime = 99.0f;
f32 gDMADrawTime = 99.0f;
s32 gScreenshotTile = -1;  // screenshot tile
s32 gScreenshotTilesX = 7;
s32 gScreenshotTilesY = 7;
u8 gGxColorUpdate = 1;

GPMetric gGPMetrics[6] = {
    {0x22, "Clocks", 0x10, "Vertex", 1},     {2, "Clip Clocks", 0x15, "Clock", 1},
    {3, "XF Wait In", 0x15, "Clock", 1},     {4, "XF Wait Out", 0x15, "Clock", 1},
    {5, "XF XFrm", 0x15, "Clock", 1},        {6, "XF Lit", 0x15, "Clock", 1},
};

#define FEPS (*(f32*)__float_epsilon)

PointLight gGxPointLights[7];
GXLightObj gGxLightObjs[7];
ValMatrix gGxInverseCamera;
s64 gDrawSyncTime;   // draw sync time
u8 gScreenshotRaw;
u8 gGxResetCurrentMtx;
u32 gGxRenderFlags;   // render flags
u32 gGxDirtyBits;   // dirty flags
u8 gGxAlphaRef;    // alpha ref
u8 gGxLightingOn;    // lighting on
u32 gGxTevColor2;   // tev color 2
s32 gLastFinishedFrame;   // last finished frame
s32 gGxFrame;   // frame
u8 gWaitingForDrawDone;    // waiting for draw done
volatile s32 gRetracesWaited;  // retraces waited (counted in the retrace callback)
volatile u8 gGxDrawDone;   // draw done (set by the draw-done callback)
s32 gGpHangTime;
s32 gGxRetraceCount;   // retraces
s32 gBlackFrameCount;   // black frames
s32 gGxRetracesSinceFlip;   // retraces since flip
u8 gScanlineEffect;    // scanline effect
GXTex* gGxAmbientMap;
GXTex* lbl_8055FD58;
GXTex* gBoundEnvMapTex;
u8 gGxDestinationAlpha;    // dst alpha
GXRenderModeObj* gRenderMode;
void* gGxFifoBuffer;  // fifo buffer
GXFifoObj* gGxFifo;
u8 gGxModelViewDirty;    // camera dirty
u32 gGxLastFlags;   // flags last applied
u8 lbl_8055FD78;
s32 lbl_8055FD7C;
void (*gTevCleanup)(void);  // tev cleanup
u8 gGxLightingDirty;
u8 gGxAppliedLighting;
u16 gGxBlendMode;   // blend
u16 gGxAppliedBlendMode;
s32 gGxLightSet;   // light set
u8 gScreenshotRunning;    // screenshot running
u8 gGxAppliedAlphaRef;
s32 gDynDataUsed;   // dynamic data used
s32 gDynDataMaxUsed;   // max dynamic data
s32 gDynDataUsageAdjustment;
u8* gDynData;   // dynamic data
s32 gDynDataFlushStart;
s32 gDynDataFlushEnd;
s32 gGxLightSetCount;   // light sets
GXLightSet* gGxLightSets;
u8 gShadowAlphaPass;    // shadow alpha pass
u32 gGxHangCount;   // hang count
u32 gGxLastOverflowCount;
s32 gScreenshotFrameWait;
s32 gScreenshotStartTime;   // screenshot start
s32 gGxPointLightCount;   // point lights
s32 gGxLightCount;

extern "C" {

void InitializeGraphicsContext(void);
void CheckGpHangState(void);
void ResolveVisTests(void);
void SetupViewportAndInvalidateCaches(void);
void CopyDisplayToFrameBuffer(void);
void UpdateViewportSettings(void);
void UpdateGxProjection(void);
void DrawGxClearQuad(void);
void UpdateRenderState(void);
void SetupGxLights(void);
void UpdateModelViewMatrix(void);
void SetupTextureEffectStages(void);
void ResetGxIndirectStages(void);
void ResetVisTests(void);
void AssertNoActiveVisibilityTests(void);
void WriteScreenshotTile(s32 fd, int x, int y, int w, int h);
void gxEndScreenshot(void);

void fn_802CF5D0(void);
void ResetAlphaCompare(void);
int ResetDisplayAndFlush(int reset, int);
void OnGxDrawDone(void);
void OnGxDrawSync(u16 token);
static inline int DarkenPixel(int pixel) {
    return MaxI(pixel & 0xFF, pixel - 0x400);
}

void OnGxPreRetrace(u32 count);

GXColor CreateGXColor(u8 r, u8 g, u8 b, u8 a) {
    GXColor c;
    c.r = r;
    c.g = g;
    c.b = b;
    c.a = a;
    return c;
}

GXColor ConvertArgbToGxColor(u32 argb) { return CreateGXColor(argb >> 16, argb >> 8, argb, argb >> 24); }

void InitializeFrameBuffer(void) {
    GXRenderModeObj* rm = gRenderMode;
    u32 n = ((rm->fbWidth + 15) & 0xFFF0) * rm->xfbHeight * 2;
    gExternalFrameBuffer.w = rm->fbWidth;
    gExternalFrameBuffer.h = rm->xfbHeight;
    gExternalFrameBuffer.bpp = 2;
    gExternalFrameBuffer.buf = (u16*)new ("xfb.a") u8[n];
    memset(gExternalFrameBuffer.buf, 0, n);
    gExternalFrameBuffer.cur = gExternalFrameBuffer.buf;
}

void InitializeVideoMode(void) {
    switch (VIGetTvFormat()) {
    case VI_TVFORMAT_NTSC:
        if (!IsProgressiveMode() || !VIGetDTVStatus()) {
            DebugPrint("gx: NTSC 480i");
            gRenderMode = &GXNtsc480IntDf;
        } else {
            DebugPrint("gx: NTSC 480p");
            gRenderMode = &GXNtsc480Prog;
        }
        break;
    case VI_TVFORMAT_PAL:
        DebugPrint("gx: PAL 528");
        gRenderMode = &GXPal528IntDf;
        break;
    case VI_TVFORMAT_EURGB60:
        DebugPrint("gx: EURO RGB60 480");
        gRenderMode = &GXEurgb60Hz480IntDf;
        break;
    case VI_TVFORMAT_MPAL:
        DebugPrint("gx: MPAL 480");
        gRenderMode = &GXMpal480IntDf;
        break;
    default:
        GamePanic("gx: invalid TV format");
        break;
    }
    GXAdjustForOverscan(gRenderMode, &gOverscanRenderMode, 0, 0x10);
    gRenderMode = &gOverscanRenderMode;
    gOverscanRenderMode.viWidth += 10;
    gOverscanRenderMode.viXOrigin -= 5;
}

int ResetDisplayAndFlush(int reset, int) {
    if (reset == 1) {
        ClearPostRetraceCallback();
        GXDrawDone();
        VISetBlack(TRUE);
        VIFlush();
        VIWaitForRetrace();
    }
    return 0;
}

void OnGxDrawDone(void) { gGxDrawDone = 1; }

void HandleDrawSyncToken(u16 token) {
    switch (token) {
    case 1:
        gDrawSyncTime = GetMicroseconds();
        gGxDrawDone = 0;
        break;
    case 2: {
        f32 ms = 0.001f * __cvt_sll_flt(GetMicroseconds() - gDrawSyncTime);
        gDMALastDrawTime = ms;
        f32 avg = gDMADrawTime;
        gDMADrawTime = ms + 0.95f * (avg - ms);
        ResolveVisTests();
        break;
    }
    default:
        GamePanic("gx: unhandled draw sync token %x", token);
        break;
    }
}

u16 gDrawSyncToken = 2;   // draw sync token

void OnGxDrawSync(u16 token) {
    do {
        if (++gDrawSyncToken > 2) {
            gDrawSyncToken = 1;
        }
        HandleDrawSyncToken(gDrawSyncToken);
    } while (gDrawSyncToken != token);
}

void StartGxBlink(s32 x, s32 y, s32 w, s32 h) {
    gGxBlink.x = x;
    gGxBlink.y = y;
    gGxBlink.w = w;
    gGxBlink.h = h;
    gGxBlink.pending = 1;
    gGxBlink.active = 1;
}

void CheckGpHangState(void) {
    u32 d0, c0, b0, a0, d1, c1, b1, a1;
    u8 readIdle, cmdIdle, overhi, underlow, brk;
    GXReadXfRasMetric(&c0, &d0, &a0, &b0);
    GXReadXfRasMetric(&c1, &d1, &a1, &b1);
    int clocks = d0 == d1;
    int vtx = c0 == c1;
    int xfWaitIn = (b1 - b0) != 0;
    int xfWaitOut = (a1 - a0) != 0;
    GXGetGPStatus((GXBool*)&overhi, (GXBool*)&underlow, (GXBool*)&readIdle, (GXBool*)&cmdIdle, (GXBool*)&brk);
    OSReport("GP status (%c%c%c%c%c) metric (%d%d%d%d) --> ", overhi ? 'O' : '-', underlow ? 'U' : '-',
             readIdle ? '-' : 'R', cmdIdle ? '-' : 'C', brk ? 'B' : '-', clocks, vtx, xfWaitIn, xfWaitOut);
    if (!vtx && xfWaitIn) {
        OSReport("GP hang due to XF stall bug.\n");
    } else if (!clocks && vtx && xfWaitIn) {
        OSReport("GP hang due to unterminated primitive.\n");
    } else if (!cmdIdle && clocks && vtx && xfWaitIn) {
        OSReport("GP hang due to illegal instruction.\n");
    } else if (readIdle && cmdIdle && clocks && vtx && xfWaitIn && xfWaitOut) {
        OSReport("GP appears to be not hung (waiting for input).\n");
    } else {
        OSReport("GP is in unknown state.\n");
    }
}

void CheckGraphicsHang(void) {
    u8 overhi;
    u8 dummy;
    if (gWaitingForDrawDone) {
        gRetracesWaited++;
    }
    GXGetGPStatus((GXBool*)&overhi, (GXBool*)&dummy, (GXBool*)&dummy, (GXBool*)&dummy, (GXBool*)&dummy);
    u32 n = GXGetOverflowCount();
    if (overhi && n == gGxLastOverflowCount) {
        if (++gGxHangCount >= 10) {
            OSReport("---------WARNING : HANG AT HIGH WATERMARK----------\n");
            CheckGpHangState();
            OSPanic("gx.cpp", 0x201, "Halting program");
        }
    } else {
        gGxLastOverflowCount = n;
        gGxHangCount = 0;
    }
}

void SetGpHangMetrics(int on) {
    if (on) {
        GXSetGPMetric(0x23, 0x16);
        WGPIPE.uc = 0x61;
        WGPIPE.u = 0x2402C004;
        WGPIPE.uc = 0x61;
        WGPIPE.u = 0x23000020;
        WGPIPE.uc = 0x10;
        WGPIPE.us = 0;
        WGPIPE.us = 0x1006;
        WGPIPE.u = 0x84400;
    } else {
        WGPIPE.uc = 0x61;
        WGPIPE.u = 0x24000000;
        WGPIPE.uc = 0x61;
        WGPIPE.u = 0x23000000;
        WGPIPE.uc = 0x10;
        WGPIPE.us = 0;
        WGPIPE.us = 0x1006;
        WGPIPE.u = 0;
    }
}

void EnableGpHangMetrics(void) { SetGpHangMetrics(1); }

void OnGxPreRetrace(u32 count) {
    u16* buf;
    CheckGraphicsHang();
    if (gGxRetraceCount == 4000) {
        OSReport("gx: hang? or perhaps the disk drive has powered down...\n");
    }
    Capture* cap = &gGxBlink;
    gGxRetraceCount++;
    gGxRetracesSinceFlip++;
    if (gGxRetracesSinceFlip < 5 || (!gScanlineEffect && !cap->active)) {
        return;
    }
    if (cap->pending) {
        cap->pending = 0;
        DCInvalidateRange(gExternalFrameBuffer.cur, (u32)(gExternalFrameBuffer.w * gExternalFrameBuffer.h * 2));
        u16* src = gExternalFrameBuffer.cur;
        for (int y = 0; y < cap->h; y++) {
            memcpy(&cap->data[y * cap->w],
                   src + cap->x + gExternalFrameBuffer.w * (y + cap->y), cap->w * 2);
        }
    }
    if (cap->active) {
        int m = gGxRetracesSinceFlip % 60;
        if (m != 0 && m != 45) {
            return;
        }
    } else if (gGxRetracesSinceFlip % 2 != 0) {
        return;
    }
    buf = gExternalFrameBuffer.cur;
    DCInvalidateRange(buf, (u32)(gExternalFrameBuffer.w * gExternalFrameBuffer.h * 2));
    int y = (gGxRetracesSinceFlip >> 2) & 1;
    if (gScanlineEffect) {
        for (; y < gExternalFrameBuffer.h; y += 2) {
            for (int x = 0; x < gExternalFrameBuffer.w; x++) {
                int i = y * gExternalFrameBuffer.w + x;
                buf[i] = DarkenPixel(buf[i]);
            }
        }
    }
    if (cap->active) {
        u16* dst = gExternalFrameBuffer.cur;
        if (gGxRetracesSinceFlip % 60 < 30) {
            int w = cap->w;
            for (int y = 0; y < cap->h; y++) {
                u16* d = &dst[gExternalFrameBuffer.w * (cap->y + y) + cap->x];
                u16* s = &cap->data[y * w];
                for (int x = 0; x < w; x++) {
                    d[x] = s[x];
                }
            }
        } else {
            const u16 c = cap->data[0];
            const int w = cap->w;
            for (int y = 0; y < cap->h; y++) {
                u16* d = &dst[gExternalFrameBuffer.w * (cap->y + y) + cap->x];
                int x;
                for (x = 0; x < w; x++) {
                    d[x] = c;
                }
            }
        }
    }
    DCFlushRange(gExternalFrameBuffer.cur, (u32)(gExternalFrameBuffer.bpp * (gExternalFrameBuffer.w * gExternalFrameBuffer.h)));
}

u8 gGxRegisterReset = 1;

void RegisterGxResetOnce(void) {
    if (gGxRegisterReset) {
        gGxRegisterReset = 0;
        RegisterResetCallback(ResetDisplayAndFlush, "GX");
    }
}

void fn_802CF5D0(void) {}

void ResetAlphaCompare(void) {
    gGxAlphaRef = 0;
    gGxAppliedAlphaRef = 0;
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_OR, GX_NEVER, 0);
}

void fn_802CF5F8(u32) {}

void fn_802CF5FC(void) {}

void InitializeGraphicsSystem(void) {
    lbl_8055FD7C = 0;
    gBlackFrameCount = 3;
    gGxRetracesSinceFlip = 0;
    gScanlineEffect = 0;
    gLastFinishedFrame = -0x259;
    gGxFrame = -0x258;
    gRenderMode = 0;
    gRenderTargetTex = 0;
    UpdateSystemNow();
    VIInit();
    InitializeVideoMode();
    UpdateSystemNow();
    VIConfigure(gRenderMode);
    InitializeFrameBuffer();
    UpdateSystemNow();
    SetMemAlignment(0x20);
    UseMem2ForNextAlloc();
    gDynData = new ("gc:dyndata") u8[0x177000];
    gDynDataUsed = 0;
    gGxLightSets = new ("local_flist") GXLightSet[0x800];
    gGxLightSetCount = 0;
    InitializeTextureArray();
    UpdateSystemNow();
    gGxFifoBuffer = new ("fifo_buf") u8[0x300000];
    gGxFifo = GXInit(gGxFifoBuffer, 0x300000);
    InitVertexFormats();
    InitializeGraphicsContext();
    UpdateSystemNow();
    DebugPrint("gx: done with drReset");
    SetupViewportAndInvalidateCaches();
    DebugPrint("gx: done with before render");
    UpdateSystemNow();
    ResetGraphicsState();
    DebugPrint("gx: did flip");
    UpdateSystemNow();
    RegisterGxResetOnce();
    InitializeRomFont();
    SetupSystemCallbacks();
    VISetPreRetraceCallback(OnGxPreRetrace);
    UpdateSystemNow();
    InitializeBoneManager();
    SetGxRenderFlags(0x17);
    SetBlendMode(kBlendAlpha);
    gGxDirtyBits = -1;
    u32 n = GXGetTexBufferSize(0x280, 0x1C0, GX_TF_I8, GX_FALSE, GX_FALSE);
    SetMemAlignment(0x20);
    gShadowAlphaBuffer.buf = new ("shadow alpha mem") u8[n];
    GXInitTexObj(&gShadowAlphaBuffer.obj, gShadowAlphaBuffer.buf, 0x280, 0x1C0, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXSetDrawSyncCallback(OnGxDrawSync);
    GXSetDrawDoneCallback(OnGxDrawDone);
    ResetVisTests();
    InitializeBlurTexture();
    gGpHangTime = -1;
    UpdateSystemNow();
    RegisterBackgroundTask(drIdle, "drIdle");
    RenderLoadingScreen();
    gBlackFrameCount = 0;
    VISetBlack(FALSE);
    VIFlush();
}

inline GXLightSet::GXLightSet(void) {}

int HasCurrentFrameBuffer(void) { return gExternalFrameBuffer.cur != 0; }




void InitializeGraphicsContext(void) {
    EnableGpHangMetrics();
    GXSetViewport(0.0f, 0.0f, gRenderMode->fbWidth, gRenderMode->efbHeight, 0.0f, 1.0f);
    GXSetScissor(0, 0, gRenderMode->fbWidth, gRenderMode->efbHeight);
    GXSetPixelFmt(GX_PF_RGBA6_Z24, GX_ZC_LINEAR);
    GXSetDispCopyGamma(0);
    GXSetCopyClear(CreateGXColor(0, 0, 0, 0), 0xFFFFFF);
    GXSetDither(GX_TRUE);
    VIWaitForRetrace();
    VISetNextFrameBuffer(gExternalFrameBuffer.buf);
    gExternalFrameBuffer.cur = gExternalFrameBuffer.buf;
    VIFlush();
    if (gRenderMode->tvInfo & 1) {
        VIWaitForRetrace();
    }
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_NOOP);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE1, GX_BLEND);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_CPREV, GX_CC_CPREV, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    ResetAlphaCompare();
    GXSetZCompLoc(GX_FALSE);
    gGxCamera.Identity();
    gGxModelMatrix.Identity();
    gGxCameraSide.x = 1.0f;
    gGxCameraSide.y = 0.0f;
    gGxCameraSide.z = 0.0f;
    gGxModelViewDirty = 1;
    gGxTexState.dirty = 1;
    SetGxLightColor(0xFF, 0xFF, 0xFF);
    SetGxAmbientColor(0x20, 0x20, 0x20);
    SetGxTevAlpha(1.0f);
    ValV3 dir(0.0f, -1.0f, 0.0f);
    SetGxLightDirection(&dir, 1.0f);
    SetGxViewport(0, 0, gScreenWidth, gScreenHeight);
    SetGxProjection(0.5f, 1000.0f, 1.5707964f, 1.0f);
    ValMatrix cam;
    cam.Identity();
    SetGxCamera(&cam);
    UseGxLightSet(0);
    gGxAppliedLighting = 1;
    gGxLightingOn = 0;
    gGxLightingDirty = 1;
    SetGxRenderFlags(0x17);
    DirtyAllGxState();
    SetBlendMode(kBlendAlpha);
    if (gBoundEnvMap) {
        LoadEnvironmentMapTexture(gBoundEnvMap);
    }
    if (gBoundLightmapTex) {
        BindLightmapTexture(gBoundLightmapTex);
    }
    gShadowAlphaPass = 0;
}

void CleanupGraphicsAndDisplay(void) {
    RemoveBackgroundFunction(drIdle);
    ClearPostRetraceCallback();
    VISetPreRetraceCallback((VIRetraceCallback)0);
    DebugPrint("gx: max dynamic data used = %d", gDynDataMaxUsed);
    ClearBlurTexture();
    AssertNoActiveVisibilityTests();
    ShutdownVertexFormats();
    delete[] (u8*)gShadowAlphaBuffer.buf;
    gShadowAlphaBuffer.buf = 0;
    FreeBoneMgr();
    CopyDisplayToFrameBuffer();
    VISetBlack(TRUE);
    VIFlush();
    VIWaitForRetrace();
    GXFlush();
    GXDrawDone();
    VIFlush();
    VIWaitForRetrace();
    FreeRomFont();
    delete[] (u8*)gGxFifoBuffer;
    gGxFifoBuffer = 0;
    delete[] (u8*)gExternalFrameBuffer.buf;
    gExternalFrameBuffer.buf = 0;
    FreeTextureMemory();
    delete[] gGxLightSets;
    gGxLightSets = 0;
    gExternalFrameBuffer.cur = 0;
    delete[] gDynData;
    gDynData = 0;
}

void BeginGxFrame(void) {
    GXFifoObj fifo;
    void* rd;
    void* wr;
    ResetVertexFormatState();
    gGxFrameInProgress = 1;
    gDynDataFlushStart = gDynDataUsed;
    gDynDataUsageAdjustment = 0;
    gGxTexState.dirty = 1;
    gGxLightSet = -1;
    ResetBoneMgr();
    GXSetDrawDone();
    GXFlush();
    GXGetCPUFifo(&fifo);
    GXGetFifoPtrs(&fifo, &rd, &wr);
    GXEnableBreakPt(wr);
    GXFlush();
    GXInvalidateVtxCache();
    GXSetDrawSync(1);
    gGxFrame++;
    if (!gGxFog.range && !((f32)__fabs(gGxFog.depth) <= FEPS)) {
        gGxFog.range = 1;
        gGxFog.dirty = 1;
    }
}

void SetupGraphicsFifo(void) {
    GXFifoObj fifo;
    GXGetCPUFifo(&fifo);
    void* base = GXGetFifoBase(&fifo);
    u32 size = GXGetFifoSize(&fifo);
    GXAbortFrame();
    gGxFifo = GXInit(base, size);
    InitializeGraphicsContext();
    VIConfigure(gRenderMode);
}

void FinishGxFrame(void) {
    DrawHomeMenu();
    s32 used = gDynDataUsed + gDynDataUsageAdjustment;
    gDynDataMaxUsed = used > gDynDataMaxUsed ? used : gDynDataMaxUsed;
    ProcessDeformQueues();
    GXFlush();
    GXSetDrawSync(2);
    gDynDataFlushEnd = gDynDataUsed;
    if (gDynDataFlushStart < gDynDataUsed) {
        DCFlushRange(gDynData + gDynDataFlushStart, (u32)(gDynDataUsed - gDynDataFlushStart));
    } else {
        DCFlushRange(gDynData + gDynDataFlushStart, (u32)(0x177000 - gDynDataFlushStart));
        DCFlushRange(gDynData, (u32)gDynDataFlushEnd);
    }
    gRetracesWaited = 0;
    gWaitingForDrawDone = 1;
    while (!gGxDrawDone) {
        if (gRetracesWaited > 10) {
            OSReport("---------WARNING : ABORTING FRAME----------\n");
            CheckGpHangState();
            SetupGraphicsFifo();
            SetGpHangMetrics(1);
            gGpHangTime = GetMilliseconds();
            break;
        }
    }
    gWaitingForDrawDone = 0;
    gLastFinishedFrame = gGxFrame - 1;
    GXDisableBreakPt();
}

void WaitGxFrame(void) {
    BeginGxFrame();
    FinishGxFrame();
}

void ResetGraphicsState(void) {
    gGxRetraceCount = 0;
    fn_802CF5D0();
    CopyDisplayToFrameBuffer();
    SetupViewportAndInvalidateCaches();
    gGxLightSetCount = 0;
    gGxFrameInProgress = 0;
}

void DirtyAllGxState(void) { gGxDirtyBits = -1; }

void SetGxRenderFlags(u32 flags) { gGxRenderFlags = flags; }

void* AllocDynData(u32 size) {
    s32 n = (size + 0x1F) & ~0x1F;
    s32 used = gDynDataUsed;
    if (used + n <= 0x177000) {
        gDynDataUsed = used + n;
        return gDynData + used;
    }
    gDynDataUsed = n;
    return gDynData;
}

void* AllocFrameData(u32 size) { return AllocDynData(size); }

void SetBlendMode(u32 blend) { gGxBlendMode = blend; }

void SetGxFogColor(u8 r, u8 g, u8 b) {
    GXColor col = CreateGXColor(r, g, b, 0);
    gGxFog.color.r = col.r;
    gGxFog.color.g = col.g;
    gGxFog.color.b = col.b;
    gGxFog.color.a = col.a;
    gGxFog.dirty = 1;
}

void SetFogRange(f32 start, f32 end, f32 depth) {
    gGxFog.start = start;
    if (!((f32)__fabs(depth) <= FEPS)) {
        gGxFog.range = 1;
        gGxFog.end = start + (end - start) / depth;
    } else {
        gGxFog.end = end;
        gGxFog.range = 0;
    }
    gGxFog.depth = depth;
    gGxFog.dirty = 1;
}

void SetGxTevAlpha(f32 a) {
    f32 x = Clamp((int)(255.5f * a), 0.0f, 255.0f);
    GXColor c;
    c.r = c.g = c.b = 0xFF;
    c.a = (int)x;
    gGxLight.state.alpha = c.a;
    gGxLight.dirty = 1;
    GXSetTevColor(GX_TEVREG0, c);
    gGxTexState.dirty = 1;
}

void SetGxAmbientColor(u8 r, u8 g, u8 b) {
    gGxLight.state.amb.r = r;
    gGxLight.state.amb.g = g;
    gGxLight.state.amb.b = b;
    gGxLight.state.amb.a = 0xFF;
    gGxLight.dirty = 1;
}

void SetGxLightColor(u8 r, u8 g, u8 b) {
    gGxLight.state.color.r = r;
    gGxLight.state.color.g = g;
    gGxLight.state.color.b = b;
    gGxLight.state.color.a = 0;
    gGxLight.dirty = 1;
}

void SetGxLightDirection(const V3* dir, f32 scale) {
    gGxLight.state.dir.x = dir->x;
    gGxLight.state.dir.y = dir->y;
    gGxLight.state.dir.z = dir->z;
    gGxLight.state.scale = scale;
    gGxLight.dirty = 1;
}

void SetGxViewport(s32 x, s32 y, s32 w, s32 h) {
    if (gRenderTargetTex == 0) {
        y = 0.5f + 448.0f * y / 480.0f;
        h = 0.5f + 448.0f * h / 480.0f;
    }
    DrawGxClearQuad();
    gGxViewSetup.vx = x;
    gGxViewSetup.vy = y;
    gGxViewSetup.vw = w;
    gGxViewSetup.vh = h;
    gGxViewSetup.vpDirty = 1;
    gGxViewSetup.dirty = 1;
    gGxViewSetup.aspect = (f32)w / (f32)h;
}

void ClearGxScreen(u32 color, u8 on) {
    gGxViewSetup.overlayC = on;
    gGxViewSetup.overlayZ = 1;
    GXColor col = ConvertArgbToGxColor(color);
    gGxViewSetup.overlay.r = col.r;
    gGxViewSetup.overlay.g = col.g;
    gGxViewSetup.overlay.b = col.b;
    gGxViewSetup.overlay.a = col.a;
}

void SetGxProjection(f32 n, f32 f, f32 fovy, f32 zoom) {
    gGxViewSetup.dirty = 1;
    gGxViewSetup.nearZ = n;
    gGxViewSetup.farZ = f;
    gGxViewSetup.fovy = fovy;
    gGxViewSetup.zoom = zoom;
    gGxViewSetup.tanHalf = tan(fovy / 2.0f);
    gGxFog.nearZ = n;
    gGxFog.farZ = f;
    gGxFog.dirty = 1;
}

void SetGxCamera(const ValMatrix* cam) {
    ProcessDeformQueues();
    gGxCamera = *cam;
    V3 up;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    PSVECCrossProduct(&up, &cam->rot.z, &gGxCameraSide);
    f32 mag = PSVECMag(&gGxCameraSide);
    mag = MaxF(mag, 0.05f);
    f32 inv = 1.0f / mag;
    gGxModelViewDirty = 1;
    gGxCameraSide.x *= inv;
    gGxCameraSide.y *= inv;
    gGxCameraSide.z *= inv;
}

void SetGxAmbientMap(GXTex* p) { gGxAmbientMap = p; }

s32 AddLightSet(const ValMatrix* view) {
    s32 n = gGxLightSetCount;
    if (n >= 0x800) {
        return 0;
    }
    GXLightSet* s = &gGxLightSets[n];
    gGxLightSetCount = n + 1;
    s->view = *view;
    s->light = gGxLight.state;
    return n + 1;
}

void UseGxLightSet(u32 set) {
    if (set == gGxLightSet) {
        return;
    }
    if (set != 0) {
        GXLightSet* s = &gGxLightSets[set - 1];
        gGxModelMatrix = s->view;
        gGxModelViewDirty = 1;
        gGxLight.state = s->light;
        gGxLight.dirty = 1;
    } else {
        ValMatrix m;
        m.Identity();
        gGxModelMatrix = m;
        gGxModelViewDirty = 1;
    }
    gGxLightSet = set;
}

// NOTE (legitimate source: invented name and body, linker-stripped in retail): linker-stripped functions, reconstructed only so the .data string pool keeps the original
// offsets (their literals stay in the pool). Bodies are guesses.
void GXCheckEnvMap(const char* name, int lut, int alpha) {
    if (lut) {
        DebugPrint("dr: custom envmap with lut data disallowed (%s)", name);
    }
    if (alpha) {
        DebugPrint("dr: custom envmap with alpha obj disallowed (%s)", name);
    }
}

void TakeScreenshot(const char* name, int announce) {
    if (gScreenshotTile >= 0) {
        DebugPrint("gx: aborting screenshot...");
        gScreenshotTile = gScreenshotTilesX * gScreenshotTilesY;
        return;
    }
    gScreenshotRunning = 1;
    int n = 0x100;
    char* d = gScreenshotName;
    while ((*d++ = *name++) != 0) {
        if (--n <= 0) {
            d[-1] = 0;
            break;
        }
    }
    if (announce) {
        DebugPrint("gx: taking %d x %d screenshot!", gScreenshotTilesX * gExternalFrameBuffer.w,
                    gScreenshotTilesY * gExternalFrameBuffer.h);
        gScreenshotTile = 0;
    }
}

// NOTE (legitimate source: invented name and body, linker-stripped in retail): linker-stripped (see GXCheckEnvMap).
void GXScreenshotNumbered(int n) {
    char name[32];
    sprintf(name, "tmp_screenshot%02d.tga", n);
    TakeScreenshot(name, 1);
}

void SetScreenshotTiles(s32 tx, s32 ty, u8 raw) {
    gScreenshotRaw = raw;
    gScreenshotTilesX = tx;
    gScreenshotTilesY = ty;
}

void fn_802D08C4(u8 on) { lbl_8055FD78 = on; }

void SetCullMode(int mode) {
    int m;
    switch (mode) {
    case 1:
        m = 1;
        break;
    case 2:
        m = 2;
        break;
    case 0:
        m = 0;
        break;
    default:
        m = 0;
        break;
    }
    GXSetCullMode((GXCullMode)m);
}

// Writes one screenshot tile (x, y in the full w x h image); empty in this build.
void WriteScreenshotTile(s32 fd, int x, int y, int w, int h) {}

// The 18 bytes written before screenshot pixels. The unused colour-map
// specification occupies five bytes, so the four 16-bit image fields start at 8.
struct TgaHeader {
    u8 id_length;
    u8 color_map_type;
    u8 image_type;
    u8 color_map[5];
    u16 x_origin;
    u16 y_origin;
    u16 width;
    u16 height;
    u8 pixel_bits;
    u8 descriptor;
};

void WriteTgaHeader(s32 fd, int w, int h) {
    TgaHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.x_origin = 0;
    hdr.y_origin = 0;
    hdr.width = w;
    hdr.height = h;
    hdr.id_length = 0;
    hdr.color_map_type = 0;
    hdr.image_type = 2;
    hdr.pixel_bits = 0x18;
    hdr.descriptor = 0;
    SwapHalf(&hdr.x_origin);
    SwapHalf(&hdr.y_origin);
    SwapHalf(&hdr.width);
    SwapHalf(&hdr.height);
    WriteFileData(fd, &hdr, sizeof(hdr));
}

void gxEndScreenshot(void) {}

int gScreenshotFile = -1;  // screenshot file

void TakeGxScreenshot(void) {
    if (!gScreenshotRunning) {
        return;
    }
    if (gScreenshotTile < 0) {
        gScreenshotRunning = 0;
        gxEndScreenshot();
        return;
    }
    if (++gScreenshotFrameWait <= 2) {
        return;
    }
    gScreenshotFrameWait = 0;
    if (gScreenshotTile == 0) {
        gScreenshotFile = CreateFileFromName(gScreenshotName);
        if (gScreenshotFile == -1) {
            DebugPrint("gx: can't create %s", gScreenshotName);
            gScreenshotRunning = 0;
            gScreenshotTile = -1;
            return;
        }
        gScreenshotStartTime = GetMilliseconds();
        DebugPrint("gx: starting screenshot %s", gScreenshotName);
        if (!gScreenshotRaw) {
            WriteTgaHeader(gScreenshotFile, gExternalFrameBuffer.w * gScreenshotTilesX, gExternalFrameBuffer.h * gScreenshotTilesY);
        }
    }
    s32 tile = gScreenshotTile;
    if (tile < gScreenshotTilesX * gScreenshotTilesY) {
        int tx = tile % gScreenshotTilesX;
        int ty = tile / gScreenshotTilesX;
        DebugPrint(" tile %d / %d", tile + 1, gScreenshotTilesX * gScreenshotTilesY);
        WriteScreenshotTile(gScreenshotFile, gExternalFrameBuffer.w * tx, gExternalFrameBuffer.h * ty, gExternalFrameBuffer.w * gScreenshotTilesX,
                    gExternalFrameBuffer.h * gScreenshotTilesY);
        gScreenshotTile++;
    }
    if (gScreenshotTile >= gScreenshotTilesX * gScreenshotTilesY) {
        gScreenshotRunning = 0;
        gScreenshotTile = -1;
        FileClose(&gScreenshotFile);
        gScreenshotFile = -1;
        DebugPrint("gx: screenshot %s complete (%1.1f s)", gScreenshotName,
                    0.001f * (GetMilliseconds() - gScreenshotStartTime));
    }
}

// NOTE (legitimate source: invented name and body, linker-stripped in retail): linker-stripped (see GXCheckEnvMap).
void GXPrintRow(const f32* v) { DebugPrint(" %5.2f %5.2f %5.2f %5.2f ", v[0], v[1], v[2], v[3]); }

void SetupViewportAndInvalidateCaches(void) {
    GXRenderModeObj* rm = gRenderMode;
    if (rm->field_rendering) {
        GXSetViewportJitter(0.0f, 0.0f, rm->fbWidth, rm->efbHeight, 0.0f, 1.0f, VIGetNextField());
    } else {
        GXSetViewport(0.0f, 0.0f, rm->fbWidth, rm->efbHeight, 0.0f, 1.0f);
    }
    GXInvalidateVtxCache();
    GXInvalidateTexAll();
}

void CopyDisplayToFrameBuffer(void) {
    gGxRetracesSinceFlip = 0;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);
    TakeGxScreenshot();
    GXSetColorUpdate(gGxColorUpdate);
    gGxLastFlags |= 1;
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    gGxLastFlags = (gGxLastFlags | 2) & ~4;
    u16 h = GXSetDispCopyYScale(GXGetYScaleFactor(gRenderMode->efbHeight, gRenderMode->xfbHeight));
    GXSetDispCopySrc(0, 0, gRenderMode->fbWidth, gRenderMode->efbHeight);
    GXSetDispCopyDst(gRenderMode->fbWidth, h);
    GXSetCopyFilter(gRenderMode->aa, gRenderMode->sample_pattern, GX_TRUE, gRenderMode->vfilter);
    GXCopyDisp(gExternalFrameBuffer.cur, GX_TRUE);
    VISetNextFrameBuffer(gExternalFrameBuffer.cur);
    if (gBlackFrameCount > 0) {
        gBlackFrameCount--;
        VISetBlack(TRUE);
    } else {
        gBlackFrameCount = 0;
        VISetBlack(FALSE);
    }
    VIFlush();
    gExternalFrameBuffer.cur = gExternalFrameBuffer.buf;
    DirtyAllGxState();
}

void ConvertMatrixToOpenGLFormat(Mtx out, const ValMatrix* m) {
    out[0][0] = m->rot.x.x;
    out[1][0] = m->rot.x.y;
    out[2][0] = -m->rot.x.z;
    out[0][1] = m->rot.y.x;
    out[1][1] = m->rot.y.y;
    out[2][1] = -m->rot.y.z;
    out[0][2] = m->rot.z.x;
    out[1][2] = m->rot.z.y;
    out[2][2] = -m->rot.z.z;
    out[0][3] = m->pos.x;
    out[1][3] = m->pos.y;
    out[2][3] = -m->pos.z;
}

void SetAlphaPassState(int pass) {
    if (pass == 0) {
        GXSetAlphaCompare(GX_LEQUAL, gGxAlphaRef, GX_AOP_OR, GX_NEVER, 0);
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    } else if (pass == 1) {
        GXSetAlphaCompare(GX_GREATER, gGxAlphaRef, GX_AOP_OR, GX_NEVER, 0);
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    }
}

int ConvertBlendMode(int f) {
    switch (f) {
    case 8:
        return 2;
    case 9:
        return 3;
    }
    return f;
}

static inline void ApplyBlend(void) {
    if (gGxBlendMode == kBlendNone) {
        GXSetBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ZERO, GX_LO_NOOP);
    } else {
        int hi = gGxBlendMode >> 8;
        int lo = gGxBlendMode & 0xFF;
        GXSetBlendMode(GX_BM_BLEND, (GXBlendFactor)(ConvertBlendMode(hi)), (GXBlendFactor)(ConvertBlendMode(lo)), GX_LO_NOOP);
    }
}

static inline GXColor ScaleColor(const GXColor& c, f32 s) {
    GXColor out;
    out.r = (int)(s * c.r);
    out.g = (int)(s * c.g);
    out.b = (int)(s * c.b);
    out.a = c.a;
    return out;
}

void UpdateRenderState(void) {
    if (gShadowAlphaPass) {
        return;
    }
    u32 f = gGxRenderFlags;
    u32 d = gGxDirtyBits | (f ^ gGxLastFlags);
    gGxDirtyBits = 0;
    if (d) {
        if (d & 6) {
            if (f & 6) {
                int upd = (f >> 1) & 1;
                GXSetZMode(GX_TRUE, f & 4 ? GX_LEQUAL : GX_ALWAYS, (GXBool)upd);
            } else {
                GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
            }
        }
        if (d & 1) {
            GXSetColorUpdate((GXBool)(gGxRenderFlags & 1));
        }
        if (d & 0x10) {
            GXSetAlphaUpdate((GXBool)((gGxRenderFlags >> 4) & 1));
        }
        if (d & 0x20) {
            GXSetTevColor(GX_TEVREG1, (*(GXColor*)&gGxTevColor2));
        }
        if (d & 0x40) {
            if (gGxRenderFlags & 0x40) {
                GXSetDstAlpha(GX_FALSE, 0);
                GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_NEVER, 0);
            } else {
                GXSetDstAlpha(GX_TRUE, gGxDestinationAlpha);
                ResetAlphaCompare();
            }
            gGxTexState.dirty = 1;
        }
        if (d & 0x80) {
            ApplyBlend();
            gGxAppliedBlendMode = gGxBlendMode;
            gGxTexState.dirty = 1;
        }
        if (d & 0x100) {
            gGxTexState.dirty = 1;
        }
        gGxLastFlags = gGxRenderFlags;
    }
    if (gGxAlphaRef != gGxAppliedAlphaRef) {
        GXSetAlphaCompare(GX_GREATER, gGxAlphaRef, GX_AOP_OR, GX_NEVER, 0);
        gGxAppliedAlphaRef = gGxAlphaRef;
    }
    if (gGxBlendMode != gGxAppliedBlendMode) {
        ApplyBlend();
        gGxAppliedBlendMode = gGxBlendMode;
        gGxTexState.dirty = 1;
    }
    if (gBoneWordsChanged) {
        GXSetTevColor(GX_TEVREG2, ConvertArgbToGxColor(gBoneWords[1]));
        gBoneWordsChanged = 0;
    }
    if (gGxFog.dirty) {
        gGxFog.dirty = 0;
        GXSetFog(gGxFog.range ? GX_FOG_PERSP_LIN : GX_FOG_NONE, gGxFog.color, gGxFog.start, gGxFog.end, gGxFog.nearZ, gGxFog.farZ);
    }
    if (gGxLight.dirty) {
        gGxLight.dirty = 0;
        GXColor w = CreateGXColor(0xFF, 0xFF, 0xFF, 0xFF);
        GXColor k = CreateGXColor(0, 0, 0, 0xFF);
        V3 p;
        ScaleVector(&p, gGxLight.state.dir, -1048576.0f);
        GXInitLightPos(&gGxLight.obj, p.x, p.y, -p.z);
        GXInitLightColor(&gGxLight.obj, (ScaleColor(gGxLight.state.color, gGxLight.state.scale)));
        GXInitLightDistAttn(&gGxLight.obj, 1.0f, 1.0f, GX_DA_OFF);
        GXLoadLightObjImm(&gGxLight.obj, GX_LIGHT0);
        GXSetChanMatColor(GX_COLOR0, w);
        GXSetChanMatColor(GX_ALPHA0, CreateGXColor(0, 0, 0, gGxLight.state.alpha));
        GXSetChanAmbColor(GX_COLOR0, gGxLight.state.amb);
        GXSetChanAmbColor(GX_ALPHA0, k);
    }
    if (gGxLightingOn != gGxAppliedLighting || gGxLightingDirty) {
        gGxAppliedLighting = gGxLightingOn;
        gGxLightingDirty = 0;
        if (gGxTexState.mode == 0) {
            gGxTexState.dirty = 1;
        }
        GXSetNumChans(1);
        if (gGxLightingOn) {
            GXSetChanCtrl(GX_COLOR0, GX_TRUE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT0, GX_DF_CLAMP, GX_AF_NONE);
            GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        } else {
            GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
            GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        }
    }
}

void UpdateGxProjection(void) {
    if (!gGxViewSetup.dirty) {
        return;
    }
    gGxViewSetup.dirty = 0;
    f32 k = gRenderTargetTex ? 1.0f : 448.0f / 480.0f;
    f32 aspect = gGxViewSetup.aspect * (k / gGxViewSetup.zoom);
    f32 half = 0.5f * gGxViewSetup.fovy;
    f32 fovy = 2.0f * (f32)atan((f32)tan(half) / aspect);
    f32 m[4][4];
    C_MTXPerspective(m, fovy / 0.017453292f, aspect, gGxViewSetup.nearZ, gGxViewSetup.farZ);
    if (gRenderTargetTex == 0 && gScreenshotTile >= 0 && gScreenshotTile < gScreenshotTilesX * gScreenshotTilesY) {
        int tx = gScreenshotTile % gScreenshotTilesX;
        int ty = gScreenshotTile / gScreenshotTilesX;
        f32 sx = 1.0f / gScreenshotTilesX;
        f32 sy = 1.0f / gScreenshotTilesY;
        m[0][0] = m[0][0] / sx;
        m[1][1] = m[1][1] / sy;
        m[0][2] = m[0][2] + (tx * 2 - gScreenshotTilesX + 1);
        m[1][2] = m[1][2] - (ty * 2 - gScreenshotTilesY + 1);
    }
    GXSetProjection(m, GX_PERSPECTIVE);
}

void UpdateViewportSettings(void) {
    if (!gGxViewSetup.vpDirty) {
        return;
    }
    gGxViewSetup.vpDirty = 0;
    if (gRenderMode->field_rendering) {
        GXSetViewportJitter(gGxViewSetup.vx, gGxViewSetup.vy, gGxViewSetup.vw, gGxViewSetup.vh, 0.0f, 1.0f, VIGetNextField());
    } else {
        GXSetViewport(gGxViewSetup.vx, gGxViewSetup.vy, gGxViewSetup.vw, gGxViewSetup.vh, 0.0f, 1.0f);
    }
    GXSetScissor((u32)gGxViewSetup.vx, (u32)gGxViewSetup.vy, (u32)gGxViewSetup.vw, (u32)gGxViewSetup.vh);
    ResetVertexFormatState();
}

void SetupLightWithDirection(GXLightObj* l, const V3* pos, const V3* cam, GXColor color, f32 radius) {
    GXInitLightColor(l, color);
    V3 d;
    d.x = pos->x + cam->x;
    d.y = pos->y + cam->y;
    d.z = pos->z + cam->z;
    f32 mag = PSVECMag(&d);
    mag = MaxF(mag, 0.001f);
    f32 inv = -1.0f / mag;
    d.x *= inv;
    d.y *= inv;
    d.z *= inv;
    GXInitSpecularDirHA(l, cam->x, cam->y, -cam->z, d.x, d.y, -d.z);
    GXInitLightAttn(l, 0.0f, 0.0f, 1.0f, radius / 2.0f, 0.0f, 1.0f - radius / 2.0f);
}

void SetupGxLights(void) {
    V3 d;
    d.x = gGxModelMatrix.pos.x - gGxCamera.pos.x;
    d.y = gGxModelMatrix.pos.y - gGxCamera.pos.y;
    d.z = gGxModelMatrix.pos.z - gGxCamera.pos.z;
    f32 mag = PSVECMag(&d);
    mag = MaxF(mag, 0.001f);
    f32 inv = 1.0f / mag;
    gGxLightCount = 0;
    d.x *= inv;
    d.y *= inv;
    d.z *= inv;
    if (gGxPointLightCount > 0) {
        PointLight* p = gGxPointLights;
        GXLightObj* o = gGxLightObjs;
        for (int i = 0; i < gGxPointLightCount; i++) {
            SetupLightWithDirection(o, &d, &p->pos, p->color, p->radius);
            p++;
            o++;
        }
        gGxLightCount = gGxPointLightCount;
    } else {
        SetupLightWithDirection(gGxLightObjs, &d, &gGxLight.state.dir, ScaleColor(gGxLight.state.color, gGxLight.state.scale), 64.0f);
        gGxLightCount++;
    }
    u32 mask = 0;
    int i;
    GXLightObj* o = gGxLightObjs;
    for (i = 0; i < gGxLightCount; i++) {
        u32 bit = 2 << i;
        GXLoadLightObjImm(o, (GXLightID)bit);
        mask |= bit;
        o++;
    }
    GXSetNumChans(2);
    GXSetChanCtrl(GX_COLOR1, GX_TRUE, GX_SRC_REG, GX_SRC_REG, (GXLightID)mask, GX_DF_NONE, GX_AF_SPEC);
    GXSetChanCtrl(GX_ALPHA1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
}

void LoadVerticalTexMatrix(void) {
    f32 m[2][4] = {{0.0f, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 0.0f, 0.5f}};
    m[0][0] = 0.5f * -gGxModelMatrix.rot.x.y;
    m[0][1] = 0.5f * -gGxModelMatrix.rot.y.y;
    m[0][2] = 0.5f * -gGxModelMatrix.rot.z.y;
    GXLoadTexMtxImm(m, GX_TEXMTX1, GX_MTX_2x4);
}

void UpdateModelViewMatrix(void) {
    if (!gGxModelViewDirty) {
        return;
    }
    gGxModelViewDirty = 0;
    ValMatrix inv;
    Invert(&inv, &gGxCamera);
    ValMatrix w;
    MulRigidMtx(&w, gGxModelMatrix, &inv);
    ConvertMatrixToOpenGLFormat(gGxPositionMatrix, &w);
    GXLoadPosMtxImm(gGxPositionMatrix, GX_PNMTX0);
    if (gGxResetCurrentMtx) {
        gGxResetCurrentMtx = 0;
        GXSetCurrentMtx(GX_PNMTX0);
    }
    switch (gGxTexState.mode) {
    case 2:
    case 3: {
        // Projected texture: express the model frame in the projector's look-at frame.
        Mtx b;
        ValMatrix look;
        ValMatrix li;
        ValMatrix lw;
        Mtx m;
        Mtx t;
        Mtx s;
        Mtx st;
        SetupCameraOrientation(&look, &gGxCamera.pos, &gGxModelMatrix.pos);
        Invert(&li, &look);
        MulRigidMtx(&lw, gGxModelMatrix, &li);
        ConvertMatrixToOpenGLFormat(m, &lw);
        PSMTXInvXpose(m, b);
        PSMTXScale(s, 0.5f, -0.5f, 0.0f);
        PSMTXTrans(t, 0.5f, 0.5f, 1.0f);
        PSMTXConcat(t, s, st);
        GXLoadTexMtxImm(b, GX_TEXMTX4, GX_MTX_3x4);
        GXLoadTexMtxImm(st, GX_PTTEXMTX4, GX_MTX_3x4);
        break;
    }
    case 1:
    case 5: {
        Mat3 rotv = gGxModelMatrix.rot;
        rotv.Transpose();
        f32 m[2][4] = {{0.0f, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 0.0f, 0.5f}};
        m[0][0] = 0.5f * rotv.x.x;
        m[0][1] = 0.5f * rotv.x.y;
        m[0][2] = 0.5f * rotv.x.z;
        m[1][0] = 0.5f * rotv.y.x;
        m[1][1] = 0.5f * rotv.y.y;
        m[1][2] = 0.5f * rotv.y.z;
        GXLoadTexMtxImm(m, GX_TEXMTX4, GX_MTX_2x4);
        break;
    }
    case 4:
        SetupGxLights();
        break;
    }
    Mtx n;
    ConvertMatrixToOpenGLFormat(n, &gGxModelMatrix);
    n[0][3] = n[1][3] = n[2][3] = 0.0f;
    GXLoadNrmMtxImm(n, GX_PNMTX0);
    if (gGxTexState.mode == 2) {
        LoadVerticalTexMatrix();
    }
}

void DrawGxClearQuad(void) {
    if (!gGxViewSetup.overlayC && !gGxViewSetup.overlayZ) {
        return;
    }
    UpdateViewportSettings();
    ValMatrix id;
    id.Identity();
    Mtx pm;
    ConvertMatrixToOpenGLFormat(pm, &id);
    GXLoadPosMtxImm(pm, GX_PNMTX0);
    f32 hw = 0.5f * gGxViewSetup.vw;
    f32 hh = 0.5f * gGxViewSetup.vh;
    f32 o[4][4];
    C_MTXOrtho(o, hh, -hh, -hw, hw, 1.0f, 2.0f);
    GXSetProjection(o, GX_ORTHOGRAPHIC);
    GXSetDstAlpha(GX_FALSE, 0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_NOOP);
    GXSetColorUpdate(gGxViewSetup.overlayC);
    GXSetAlphaUpdate(gGxViewSetup.overlayC);
    GXSetZMode(GX_TRUE, GX_ALWAYS, gGxViewSetup.overlayZ);
    GXSetFog(GX_FOG_NONE, gGxFog.color, 0.0f, 0.0f, 0.0f, 0.0f);
    GXSetNumTevStages(1);
    GXSetNumTexGens(0);
    GXSetTevColor(GX_TEVREG0, gGxViewSetup.overlay);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetCullMode(GX_CULL_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 4);
    for (int i = 0; i < 4; i++) {
        f32 p[3];
        p[0] = hw * (i & 1 ? -1 : 1);
        p[1] = hh * (i & 2 ? -1 : 1);
        const f32 x = p[0];
        WGPIPE.f = x;
        WGPIPE.f = p[1];
        p[2] = 1.99999f;
        WGPIPE.f = p[2];
    }
    GXSetNumTexGens(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetDstAlpha(GX_TRUE, gGxDestinationAlpha);
    gGxViewSetup.overlayZ = 0;
    gGxViewSetup.overlayC = 0;
    DirtyAllGxState();
    gGxViewSetup.dirty = 1;
    UpdateGxProjection();
    gGxTexState.dirty = 1;
    gGxModelViewDirty = 1;
    gGxLight.dirty = 1;
    gGxFog.dirty = 1;
    ResetVertexFormatState();
}

void UpdateGxDrawState(void) {
    UpdateGxProjection();
    UpdateViewportSettings();
    DrawGxClearQuad();
    UpdateRenderState();
}

void ResetGxIndirectStages(void) {
    GXSetNumIndStages(0);
    for (int i = 0; i < 4; i++) {
        GXSetTevDirect((GXTevStageID)i);
    }
}

void SetupTextureEffectStages(void) {
    u8 lmap = gGxTexState.lmap;
    u8 envA;
    u8 base2;
    base2 = gGxTexState.base2;
    envA = gGxTexState.envA;
    int stage = 0;
    int alphaOnly = (gGxRenderFlags >> 6) & 1;
    int coord = 0;
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, (u32)(gGxTexState.texMtx ? 0x1E : 0x3C), GX_FALSE, GX_PTIDENTITY);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    if (alphaOnly) {
        GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    } else if (lmap) {
        GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
        coord = 1;
        GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
        stage = 1;
        GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP3, GX_COLOR0A0);
        GXSetTevOp(GX_TEVSTAGE1, GX_MODULATE);
    } else {
        int in[4];
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
        int n = 0;
        if (0x100 & gGxRenderFlags) {
            in[0] = 4;
            n = 1;
        }
        if (gGxLight.state.alpha < 0xFF) {
            in[n++] = 1;
        }
        if (!gGxLightingOn && n < 2) {
            in[n++] = 5;
        }
        while (n < 2) {
            in[n++] = 6;
        }
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, (GXTevAlphaArg)(in[0]), (GXTevAlphaArg)(in[1]), GX_CA_ZERO);
    }
    if (base2) {
        stage++;
        GXSetTevOrder((GXTevStageID)stage, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR0A0);
        GXSetTevColorOp((GXTevStageID)stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevColorIn((GXTevStageID)stage, GX_CC_CPREV, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
        GXSetTevAlphaOp((GXTevStageID)stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn((GXTevStageID)stage, GX_CA_ZERO, GX_CA_APREV, GX_CA_TEXA, GX_CA_ZERO);
    }
    if (envA) {
        coord++;
        GXSetTexCoordGen2((GXTexCoordID)coord, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX5, GX_FALSE, GX_PTIDENTITY);
        stage++;
        GXSetTevOrder((GXTevStageID)stage, (GXTexCoordID)coord, GX_TEXMAP5, GX_COLOR_NULL);
        GXSetTevColorIn((GXTevStageID)stage, GX_CC_CPREV, GX_CC_TEXC, GX_CC_TEXA, GX_CC_ZERO);
        GXSetTevColorOp((GXTevStageID)stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn((GXTevStageID)stage, GX_CA_APREV, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
        GXSetTevAlphaOp((GXTevStageID)stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    }
    GXSetNumTevStages((u8)(stage + 1));
    GXSetNumTexGens((u8)(coord + 1));
    if (gGxTexState.ind) {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_NOOP);
        GXSetNumIndStages(1);
        GXSetTevIndirect(GX_TEVSTAGE0, GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_ST, GX_ITM_0, GX_ITW_OFF, GX_ITW_OFF, GX_FALSE, GX_FALSE, GX_ITBA_OFF);
        GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD1, GX_TEXMAP2);
        GXSetNumTexGens(2);
        GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX1, GX_FALSE, GX_PTIDENTITY);
        gTevCleanup = ResetGxIndirectStages;
    }
}

void SetupChannelOne(void) {
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    SetupTevSwapModes();
}

static inline bool TexChanged(void) { return memcmp(&gGxAppliedTexState, &gGxTexState, sizeof(TexState)) != 0; }

void ApplyGxTexState(void) {
    if (!gShadowAlphaPass && TexChanged()) {
        if (gTevCleanup) {
            gTevCleanup();
            gTevCleanup = 0;
        }
        switch (gGxTexState.mode) {
        case 1:
            gGxModelViewDirty = 1;
            ConfigureTextureStage0();
            gTevCleanup = ResetTevSwap0;
            break;
        case 5:
            gGxModelViewDirty = 1;
            SetupTevEnvMapModulation();
            gTevCleanup = ResetTevEnvMapModulation;
            break;
        case 2:
            gGxModelViewDirty = 1;
            if (gGxTexState.envA) {
                SetupTevEnvA();
                gTevCleanup = ResetTevSwap01;
            } else {
                SetupTextureAndTevStages();
                gTevCleanup = ResetTevSwapTableAndIndirect;
            }
            break;
        case 4:
            SetupGxLights();
            SetupTevNormalTexGen();
            gTevCleanup = SetupChannelOne;
            gGxModelViewDirty = 1;
            break;
        case 3:
            if (gGxBlendMode == kBlendAdd) {
                SetupTextureEffectStages();
            } else {
                if (gGxTexState.base2) {
                    ConfigureRenderPipeline();
                    gTevCleanup = ResetTevSwap012AndIndirect;
                } else {
                    ConfigureTextureAndTevStages();
                    gTevCleanup = ResetTevSwapAndIndirect;
                }
                gGxModelViewDirty = 1;
            }
            break;
        case 0:
            SetupTextureEffectStages();
            break;
        }
        gGxTexState.dirty = 0;
        gGxAppliedTexState = gGxTexState;
    }
    UpdateModelViewMatrix();
}

V3* GetGxLightDir(void) { return &gGxLight.state.dir; }

GXRenderModeObj* GetGxRenderMode(void) { return gRenderMode; }

void InvertCameraMatrix(void) {
    const ValMatrix* m = &gGxCamera;
    ValMatrix* out = &gGxInverseCamera;
    out->rot = m->rot;
    out->rot.Transpose();
    MulVecT(&out->pos, &m->pos, &m->rot);
    out->pos.x *= -1.0f;
    out->pos.y *= -1.0f;
    out->pos.z *= -1.0f;
    GXSetCurrentMtx(GX_PNMTX0);
}

void LoadGxPositionMatrix(const ValMatrix* m, int slot) {
    if (slot == 0) {
        gGxModelViewDirty = 1;
        gGxLightSet = -1;
    }
    ValMatrix t;
    MulRigidMtx(&t, *m, &gGxInverseCamera);
    ConvertMatrixToOpenGLFormat(gGxPositionMatrix, &t);
    GXLoadPosMtxImm(gGxPositionMatrix, (u32)(slot * 3));
}

void LoadGxPosMtx0(const ValMatrix* m) { LoadGxPositionMatrix(m, 0); }

u16* GetFramebuffer(s32* w, s32* h) {
    GXDrawDone();
    VIFlush();
    gExternalFrameBuffer.hold = 1;
    *w = gExternalFrameBuffer.w;
    *h = gExternalFrameBuffer.h;
    return gExternalFrameBuffer.cur;
}

void UpdateFrameBuffer(void) {
    gExternalFrameBuffer.hold = 0;
    DCFlushRange(gExternalFrameBuffer.cur, (u32)(gExternalFrameBuffer.bpp * (gExternalFrameBuffer.w * gExternalFrameBuffer.h)));
    VISetNextFrameBuffer(gExternalFrameBuffer.cur);
    VIFlush();
    VIWaitForRetrace();
    VISetBlack(FALSE);
    gExternalFrameBuffer.cur = gExternalFrameBuffer.buf;
}

void SetGxAlphaUpdate(int on) { gGxRenderFlags = on ? gGxRenderFlags | 0x10 : gGxRenderFlags & ~0x10; }

void SetDestinationAlpha(u8 a) {
    gGxDestinationAlpha = a;
    GXSetDstAlpha(GX_TRUE, a);
}

void SetHalfIndTexMtx(void) {
    f32 m[2][3] = {{0.5f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f}};
    GXSetIndTexMtx(GX_ITM_0, m, 1);
}

void SetBoundEnvMapTex(GXTex* p) { gBoundEnvMapTex = p; }

GXTexObj* GetAmbientMapTexObj(void) { return &gGxAmbientMap->obj; }

GXTexObj* GetEnvMapTexObj(void) { return &gBoundEnvMap->obj; }

GXTexObj* gxGetThreeStageEnvMap(void) { return GetEnvMapTexObj(); }

GXTexObj* gxGetTwoStageEnvMap(void) { return GetEnvMapTexObj(); }

GXTexObj* PrepareIndirectEnvMapTexture(void) {
    SetHalfIndTexMtx();
    return &gBoundEnvMapTex->obj;
}

GXTexObj* gxPrepareAmbientIndirectMap(void) { return PrepareIndirectEnvMapTexture(); }

GXTexObj* gxPrepareTwoStageIndirectMap(void) { return PrepareIndirectEnvMapTexture(); }

GXTexObj* gxPrepareThreeStageIndirectMap(void) { return PrepareIndirectEnvMapTexture(); }

GXTexObj* gxGetEnvATexture(void) { return &lbl_8055FD58->obj; }

void ApplyGxBlendMode(void) {
    ApplyBlend();
    gGxAppliedBlendMode = gGxBlendMode;
    gGxTexState.dirty = 1;
}

int BeginShadowAlphaPass(int) {
    gShadowAlphaPass = 1;
    GXSetColorUpdate(GX_FALSE);
    GXSetAlphaUpdate(GX_TRUE);
    GXSetDstAlpha(GX_FALSE, 0);
    ResetAlphaCompare();
    gGxRenderFlags &= ~0x8;
    GXSetNumTevStages(1);
    GXSetNumTexGens(0);
    GXSetZMode(GX_TRUE, GX_GEQUAL, GX_FALSE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevColor(GX_TEVREG0, CreateGXColor(0, 0, 0, 4));
    return 1;
}

void SetupRenderState(void) {
    gGxTexState.dirty = 1;
    DirtyAllGxState();
    gShadowAlphaPass = 0;
    GXSetCullMode(GX_CULL_NONE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
}

void ResetGxState(void) {
    ResetAlphaCompare();
    gGxLightingDirty = 1;
    gGxTexState.dirty = 1;
    DirtyAllGxState();
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    for (int i = 0; i < 4; i++) {
        GXSetTexCoordGen2((GXTexCoordID)i, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    }
    ResetGxIndirectStages();
    if (gBoundEnvMap) {
        drReloadEnvMap();
    }
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetCurrentMtx(GX_PNMTX0);
}

void DrawFullScreenQuad(void) {
    ValMatrix id;
    id.Identity();
    Mtx pm;
    ConvertMatrixToOpenGLFormat(pm, &id);
    GXLoadPosMtxImm(pm, GX_PNMTX0);
    f32 o[4][4];
    C_MTXOrtho(o, 0.0f, 480.0f, 0.0f, 640.0f, 1.0f, 2.0f);
    GXSetProjection(o, GX_ORTHOGRAPHIC);
    GXSetCullMode(GX_CULL_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    f32 u = gGxViewSetup.vw / 640.0f;
    f32 v = u * gGxViewSetup.vh / 448.0f;
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    WGPIPE.f = 0.0f;
    WGPIPE.f = 0.0f;
    WGPIPE.f = 1.5f;
    WGPIPE.f = 0.0f;
    WGPIPE.f = 0.0f;
    WGPIPE.f = 640.0f;
    WGPIPE.f = 0.0f;
    WGPIPE.f = 1.5f;
    WGPIPE.f = u;
    WGPIPE.f = 0.0f;
    WGPIPE.f = 640.0f;
    WGPIPE.f = 480.0f;
    WGPIPE.f = 1.5f;
    WGPIPE.f = u;
    WGPIPE.f = v;
    WGPIPE.f = 0.0f;
    WGPIPE.f = 480.0f;
    WGPIPE.f = 1.5f;
    WGPIPE.f = 0.0f;
    WGPIPE.f = v;
    ResetVertexFormatState();
    gGxViewSetup.dirty = 1;
    gGxModelViewDirty = 1;
}

void DrawShadowAlphaBuffer(u32 color) {
    GXSetTexCopySrc((u16)gGxViewSetup.vx, (u16)gGxViewSetup.vy, (u16)gGxViewSetup.vw, (u16)gGxViewSetup.vh);
    GXSetTexCopyDst((u16)gGxViewSetup.vw, (u16)gGxViewSetup.vh, GX_CTF_A8, GX_FALSE);
    GXCopyTex(gShadowAlphaBuffer.buf, GX_FALSE);
    GXPixModeSync();
    GXSetColorUpdate(GX_TRUE);
    GXSetAlphaUpdate(GX_FALSE);
    GXSetDstAlpha(GX_FALSE, 0);
    GXSetNumTevStages(1);
    GXSetNumTexGens(1);
    GXLoadTexObj(&gShadowAlphaBuffer.obj, GX_TEXMAP0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_COMP_RGB8_GT, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_TEXA, GX_CA_ZERO, GX_CA_A0, GX_CA_ZERO);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    GXSetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEXCOORD0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTevColor(GX_TEVREG0, ConvertArgbToGxColor(color));
    DrawFullScreenQuad();
}

void ResetVisTests(void) {
    for (int i = 0; i < 0x40; i++) {
        gVisTests.tests[i].used = 0;
        gVisTests.tests[i].hit = 0;
    }
    gVisTests.count = 0;
}

void AssertNoActiveVisibilityTests(void) {
    VisTest* t = gVisTests.tests;
    for (int i = 0; i < 0x40; i++) {
        if (t->used) {
            GamePanic("visibility test still in use");
        }
        t++;
    }
}

void ResolveVisTests(void) {
    for (int i = 0; i < gVisTests.count; i++) {
        VisTest* t = gVisTests.queue[i];
        u32 z;
        GXPeekZ((u16)t->x, (u16)t->y, &z);
        t->hit = t->z < z;
    }
    gVisTests.count = 0;
}

VisTest* AllocateVisibilityTest(void*, f32 rate) {
    VisTest* t = 0;
    for (int i = 0; i < 0x40; i++) {
        if (!gVisTests.tests[i].used) {
            t = &gVisTests.tests[i];
            break;
        }
    }
    if (!t) {
        GamePanic("exceeded visibility test limit");
    }
    t->used = 1;
    t->hit = 0;
    t->rate = rate;
    t->vis = 0.0f;
    return t;
}

void FreeVisTest(VisTest* t) { t->used = 0; }

int UpdateVisTest(VisTest* t, const V3* p) {
    int x = p->x;
    int y = 448.0f * p->y / 480.0f;
    f32 target = t->hit ? 1.0f : 0.0f;
    if (x >= 0 && x < 0x280 && y >= 0 && y < 0x1C0) {
        t->x = x;
        t->y = y;
        f32 f = gGxViewSetup.farZ;
        f32 n = gGxViewSetup.nearZ;
        f32 z = -p->z;
        f32 range = f - n;
        t->z = __cvt_fp2unsigned(16777215.0f + 16777215.0f * ((z * (-n / range) - f * n / range) / -z));
        if (gVisTests.count < 0x40) {
            gVisTests.queue[gVisTests.count] = t;
            gVisTests.count++;
        }
    } else {
        t->hit = 0;
    }
    t->vis = Lerp(t->vis, target, t->rate);
    return t->vis >= 2.0f / 255.0f;
}

void fn_802D3BB0(void*) {}

struct QuadVtx {
    V3 pos;
    u32 color;
    f32 u, v;
};

void DrawVisTestQuad(VisTest* t, f32 r, const V3* c, const V3* a, const V3* b, u32 color) {
    int alpha = t->vis * (color >> 24);
    u32 col = (alpha << 24) | (color & 0xFFFFFF);
    u16 i[6] = {0, 1, 2, 1, 2, 3};
    QuadVtx v[4];
    v[0].pos.x = c->x + a->x * r;
    v[0].pos.y = c->y + a->y * r;
    v[0].pos.z = c->z + a->z * r;
    v[1].pos.x = c->x + b->x * r;
    v[1].pos.y = c->y + b->y * r;
    v[1].pos.z = c->z + b->z * r;
    v[2].pos.x = c->x + b->x * -r;
    v[2].pos.y = c->y + b->y * -r;
    v[2].pos.z = c->z + b->z * -r;
    v[3].pos.x = c->x + a->x * -r;
    v[3].pos.y = c->y + a->y * -r;
    v[3].pos.z = c->z + a->z * -r;
    v[0].color = v[1].color = v[2].color = v[3].color = col;
    v[0].u = v[2].u = 0.0f;
    v[1].u = v[3].u = 1.0f;
    v[0].v = v[1].v = 0.0f;
    v[2].v = v[3].v = 1.0f;
    DrawColVtxTriangles(v, 4, i, 6);
}

void ClearGxFogRange(void) {
    gGxFog.range = 0;
    gGxFog.dirty = 1;
}

void EnableTextureMatrix(void) { gGxTexState.texMtx = 1; }

void DisableTextureMatrix(void) { gGxTexState.texMtx = 0; }

void LoadTextureMatrix(int i, const f32 m[2][4]) { GXLoadTexMtxImm(m, (u32)(i * 3 + 0x1E), GX_MTX_2x4); }

void HandleGxFifoOverflow(void) {
    static s32 overflows;
    if ((overflows & 0x3F) == 0) {
        OSReport(" gx: overflowed GX FIFO! (%d)\n", overflows);
    }
    overflows++;
    GXResetOverflowCount();
    GXDisableBreakPt();
}

void SetIndirectTexture(GXTex* tex, f32 u, f32 v, int scale) {
    gGxTexState.ind = 1;
    GXLoadTexObj(&tex->obj, GX_TEXMAP2);
    f32 m[2][3] = {{u, 0.0f, 0.0f}, {0.0f, v, 0.0f}};
    GXSetIndTexMtx(GX_ITM_0, m, (s8)scale);
}

void ClearIndirectTexture(void) { gGxTexState.ind = 0; }

void SetScanlineEffect(u8 on) {
    gScanlineEffect = on;
    gGxRetracesSinceFlip = 0;
    gGxBlink.active = 0;
    gGxBlink.pending = 0;
}

int IsTakingScreenshot(void) { return gScreenshotTile >= 0; }

void SetGxBlendMode(u16 blend) { gGxBlendMode = blend; }

}  // extern "C"

/* Helper names unproven. gx saw the SimpleHeap class (same as tevbink.cpp) and two unused static users: MWCC
   drops the dead functions but keeps the strings of the inlined methods at the end of .data. */
static void HeapDelete(SimpleHeap* h) { delete h; }
static void* HeapAlloc(SimpleHeap* h, u32 n) { return h->Alloc(n); }
