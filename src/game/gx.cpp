// Sets up Wii video and sends the game's drawings to the screen.
// 1. Choose the picture format for the TV. NTSC uses progressive scan when both the
//    system setting and the video connection allow it. Show the loading screen.
// 2. Mark where this frame's temporary drawing data begins. Round requests for that data up to
//    multiples of 32 bytes and wrap to the start of the buffer if the next request will not fit.
// 3. Apply pending view and surface settings before drawing. While building the shadow mask, leave
//    ordinary depth, blending, fog, light and texture changes pending. Write the mask without changing
//    the picture's colours, then use it to darken the view.
// 4. Finish the frame by flushing the drawing data and waiting for the previous draw.
//    If the end offset is at or below the start, flush from the start mark to the
//    buffer's end and from the buffer's beginning to the end mark.
// 5. Queue the picture for display at the end of the video frame. The graphics chip's end marker
//    triggers depth comparisons for queued points. In dry daylight with one view, the sun uses
//    the previous result to fade when its projected disc is in view.
// 6. At shutdown, black out the display and release the graphics buffers.
// Talks to: kernel, romfont, vidsetup, mrender, drsurf, drtex, tevbink, discerr, shadowvol, sunflare.
#include "game/strcopy.h"
#include "game/bonemgr.h"
#include "game/bg.h"
#include "game/drsurf.h"
#include "game/tev.h"
#include "game/drtex.h"
#include "game/homebtn.h"
#include "game/vidsetup.h"
#include "game/valmatrix_mul.h"
#include <stdio.h>
#include "game/glare.h"

#include <string.h>
#include "game/common.h"
#include "game/romfont.h"
#include "game/tvtx.h"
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
#include "game/sysupdate.h"
#include "game/mrender.h"
#include "game/discerr.h"
#include "game/vec3_inl.h"
#include "game/sysconfig.h"

// GXColor: the SDK's.

// GXTexObj: the SDK's.

// GXLightObj: the SDK's.

// GXFifoObj: the SDK's.

// GXRenderModeObj: the SDK's.

extern "C" {


extern GXRenderModeObj GXNtsc480IntDf;
extern GXRenderModeObj GXNtsc480Prog;
extern GXRenderModeObj GXPal528IntDf;
extern GXRenderModeObj GXEurgb60Hz480IntDf;
extern GXRenderModeObj GXMpal480IntDf;
void GXSetGPMetric(int a, int b);
// GXCompare: the SDK's.
// GXFogType: the SDK's.
}


struct Capture {
    // 1: the next retrace that acts saves the rectangle into data.
    u8 pending;     // offset 0x0
    // 1: the rectangle blinks: data put back at retrace 0 of 60, filled with data[0] at 45.
    u8 active;      // offset 0x1
    u8 pad2[2];
    // The rectangle, in frame buffer pixels.
    s32 x;          // offset 0x4
    s32 y;          // offset 0x8
    s32 w;          // offset 0xC
    s32 h;          // offset 0x10
    // The rectangle's pixels, 16 bits each; w * h is not checked against the size.
    u16 data[0x2000];  // offset 0x14
};

struct XFB {
    // The one external frame buffer.
    u16* buf;  // offset 0x0
    // The buffer copied to and shown: always buf, or 0 after cleanup.
    u16* cur;  // offset 0x4
    s32 w;     // offset 0x8
    s32 h;     // offset 0xC
    // Bytes per pixel, 2; used for the flush sizes.
    s32 bpp;   // offset 0x10
    // 1 from GetFramebuffer until UpdateFrameBuffer; never read.
    u8 hold;   // offset 0x14
    u8 pad15[3];
};

struct Proj {
    // 1: UpdateGxProjection loads the projection again.
    u8 dirty;      // offset 0x0
    // 1: UpdateViewportSettings sets the viewport and scissor again.
    u8 vpDirty;    // offset 0x1
    u8 pad2[2];
    // Near and far planes of the projection.
    f32 nearZ;     // offset 0x4
    f32 farZ;      // offset 0x8
    // Radians. Despite the name the horizontal angle: the vertical one is 2 * atan(tan(fovy / 2) / aspect).
    f32 fovy;      // offset 0xC
    // tan(fovy / 2); never read.
    f32 tanHalf;   // offset 0x10
    // Divides the projection aspect: the horizontal view stays, the vertical one grows with it.
    f32 zoom;      // offset 0x14
    // vw / vh.
    f32 aspect;    // offset 0x18
    // Viewport and scissor rectangle in render pixels.
    s32 vx;        // offset 0x1C
    s32 vy;        // offset 0x20
    s32 vw;        // offset 0x24
    s32 vh;        // offset 0x28
    // Clear asked for by ClearGxScreen, depth and colour; DrawGxClearQuad does it and drops both.
    u8 clearDepthOn;     // offset 0x2C
    u8 clearColorOn;     // offset 0x2D
    GXColor clearColor;  // offset 0x2E
    u8 pad32[6];
};

struct Fog {
    // 1: linear perspective fog; 0: no fog.
    u8 range;      // offset 0x0
    GXColor color; // offset 0x1
    u8 pad5[3];
    // Fog distances; with a depth, end is start + (end - start) / depth of the end given.
    f32 start;     // offset 0x8
    f32 end;       // offset 0xC
    // SetFogRange's depth, 0 for no fog; BeginGxFrame turns fog back on when it is not 0.
    f32 depth;     // offset 0x10
    // Copies of the projection's near and far planes, for GXSetFog.
    f32 nearZ;     // offset 0x14
    f32 farZ;      // offset 0x18
    // 1: UpdateRenderState sets the GX fog again.
    u8 dirty;      // offset 0x1C
    u8 pad1D[3];
};

// The light as AddLightSet saves it, copied as one.
struct LightState {
    // Light colour, multiplied by scale when loaded.
    GXColor color;  // offset 0x0
    // Ambient colour of colour channel 0.
    GXColor amb;    // offset 0x4
    // Material alpha of alpha channel 0.
    u8 alpha;       // offset 0x8
    // Direction; the light is placed 1048576 units along its negation.
    ValVec3 dir;    // offset 0xC
    f32 scale;      // offset 0x18
};

// Unit-local (port ODR: other units define a different Light).
namespace {
struct Light {
    LightState state;  // offset 0x0
    GXLightObj obj; // offset 0x1C
    // 1: UpdateRenderState loads the light and channel colours again.
    u8 dirty;       // offset 0x5C
    u8 pad5D[3];
};
}  // namespace

struct GXLightSet {
    GXLightSet(void);
    // Model matrix that UseGxLightSet puts back.
    ValMatrix view;      // offset 0x0
    LightState light;    // offset 0x30
};

struct ShotBuf {
    // 640 by 448 8-bit memory: DrawShadowAlphaBuffer copies the alpha there.
    void* buf;      // offset 0x0
    GXTexObj obj;   // offset 0x4
    u8 pad24[0x20];
};

struct VisTest {
    // Frame buffer pixel tested.
    s32 x;      // offset 0x0
    s32 y;      // offset 0x4
    // The point's depth as a 24-bit Z value.
    u32 z;      // offset 0x8
    u8 used;    // offset 0xC
    // 1: the last test found the point nearer than what was drawn.
    u8 hit;     // offset 0xD
    u8 padE[2];
    // Share of the way vis moves to hit per update.
    f32 rate;   // offset 0x10
    // 0..1 eased visibility; scales the alpha of DrawVisTestQuad.
    f32 vis;    // offset 0x14
};

struct VisTests {
    VisTest tests[0x40];   // offset 0x0
    // Tests ResolveVisTests peeks next.
    VisTest* queue[0x40];  // offset 0x600
    // Length of queue.
    s32 count;             // offset 0x700
};

struct PointLight {
    // Empty constructor for the seven global point lights. Their count stays zero, so the lighting loop skips them.
    PointLight(void) {}
    // Unused: pos, color and radius of a point light; nothing sets them or the light count, which stays 0.
    ValVec3 pos;    // offset 0x0
    GXColor color;  // offset 0xC
    f32 radius;     // offset 0x10
};

#include "game/gxtex.h"
#include "game/simpletga.h"
#include <revolution/GX/GXHardware.h>

f32 gGxPositionMatrix[4][4];      // loaded position matrix
ValMatrix gGxModelMatrix;           // view
ValMatrix gGxCamera;           // camera
ValVec3 gGxCameraSide;        // camera side axis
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
    // Nothing reads gGPMetrics or its fields.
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
u32 gGxTevColor2;   // TEV register 1's color (the surface's tevColor)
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
GXTex* gGxEnvATexture;
GXTex* gBoundEnvMapTex;
u8 gGxDestinationAlpha;    // dst alpha
GXRenderModeObj* gRenderMode;
void* gGxFifoBuffer;  // fifo buffer
GXFifoObj* gGxFifo;
u8 gGxModelViewDirty;    // camera dirty
u32 gGxLastFlags;   // flags last applied
u8 lbl_8055FD78;  // written, never read
s32 lbl_8055FD7C;  // written, never read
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

void OnGxReset(void);
void ResetAlphaCompare(void);
int ResetDisplayAndFlush(int reset, int);
void OnGxDrawDone(void);
void OnGxDrawSync(u16 token);
// Reduces the pixel's high byte by four down to a minimum of zero and preserves the low byte.
static inline int DarkenPixel(int pixel) {
    return MaxI(pixel & 0xFF, pixel - 0x400);
}

void OnGxPreRetrace(u32 count);

// Packs the four bytes into a GXColor.
GXColor CreateGXColor(u8 r, u8 g, u8 b, u8 a) {
    GXColor c;
    c.r = r;
    c.g = g;
    c.b = b;
    c.a = a;
    return c;
}

// Unpacks a packed ARGB word into GX red, green, blue and alpha bytes.
GXColor ConvertArgbToGxColor(u32 argb) { return CreateGXColor(argb >> 16, argb >> 8, argb, argb >> 24); }

// Makes the external frame buffer (2 bytes a pixel, the render mode's frame buffer width by external height; its
// allocation uses the width rounded up to 16) and clears it.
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

// Picks gRenderMode for the TV format (480p only on NTSC with IsProgressiveMode and VIGetDTVStatus), then switches
// to gOverscanRenderMode, an overscan-adjusted copy with viWidth 10 wider.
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

// In the final reset phase, stop checking the disc after each display refresh, wait for drawing to finish
// and black out the display. Neither phase can cancel the reset here.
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

// GX draw completion sets the flag polled by FinishGxFrame. Draw sync token 1 clears it.
void OnGxDrawDone(void) { gGxDrawDone = 1; }

// For OnGxDrawSync: token 1 (BeginGxFrame) starts the draw timer and clears gGxDrawDone; 2 (FinishGxFrame) stores the
// draw time in gDMALastDrawTime, smooths it into gDMADrawTime and resolves the visibility tests.
void HandleDrawSyncToken(u16 token) {
    switch (token) {
    case 1:
        gDrawSyncTime = GetMicroseconds();
        gGxDrawDone = 0;
        break;
    case 2: {
        f32 ms = 0.001f * (f32)(GetMicroseconds() - gDrawSyncTime);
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

// Draw sync callback: goes through the tokens 1 and 2 in turn, handing each to HandleDrawSyncToken, until it has
// handled the one that arrived.
void OnGxDrawSync(u16 token) {
    do {
        if (++gDrawSyncToken > 2) {
            gDrawSyncToken = 1;
        }
        HandleDrawSyncToken(gDrawSyncToken);
    } while (gDrawSyncToken != token);
}

// Starts the blink effect over the rectangle.
void StartGxBlink(s32 x, s32 y, s32 w, s32 h) {
    gGxBlink.x = x;
    gGxBlink.y = y;
    gGxBlink.w = w;
    gGxBlink.h = h;
    gGxBlink.pending = 1;
    gGxBlink.active = 1;
}

// Reports (OSReport) the GP status, which counters changed between two GXReadXfRasMetric reads, and a verdict: XF
// stall bug, unterminated primitive, illegal instruction, not hung, or unknown state.
void CheckGpHangState(void) {
    u32 d0, c0, b0, a0, d1, c1, b1, a1;
    GXBool readIdle, cmdIdle, overhi, underlow, brk;
    GXReadXfRasMetric(&c0, &d0, &a0, &b0);
    GXReadXfRasMetric(&c1, &d1, &a1, &b1);
    int clocks = d0 == d1;
    int vtx = c0 == c1;
    int xfWaitIn = (b1 - b0) != 0;
    int xfWaitOut = (a1 - a0) != 0;
    GXGetGPStatus(&overhi, &underlow, &readIdle, &cmdIdle, &brk);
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

// Runs on each pre-retrace (OnGxPreRetrace): counts gRetracesWaited while FinishGxFrame waits, and halts the program
// after 10 calls in a row with the GP FIFO over its high watermark and no new overflow.
void CheckGraphicsHang(void) {
    GXBool overhi;
    GXBool dummy;
    if (gWaitingForDrawDone) {
        gRetracesWaited++;
    }
    GXGetGPStatus(&overhi, &dummy, &dummy, &dummy, &dummy);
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

// Writes BP 0x24 and 0x23 and XF 0x1006 straight to the GX FIFO: set when on (after GXSetGPMetric(0x23, 0x16)),
// zeroed when on is 0.
void SetGpHangMetrics(int on) {
    if (on) {
        GXSetGPMetric(0x23, 0x16);
        WGPIPE.uc = 0x61;
        WGPIPE.ui = 0x2402C004;
        WGPIPE.uc = 0x61;
        WGPIPE.ui = 0x23000020;
        WGPIPE.uc = 0x10;
        WGPIPE.us = 0;
        WGPIPE.us = 0x1006;
        WGPIPE.ui = 0x84400;
    } else {
        WGPIPE.uc = 0x61;
        WGPIPE.ui = 0x24000000;
        WGPIPE.uc = 0x61;
        WGPIPE.ui = 0x23000000;
        WGPIPE.uc = 0x10;
        WGPIPE.us = 0;
        WGPIPE.us = 0x1006;
        WGPIPE.ui = 0;
    }
}

// Enables the GPU performance counters and register settings used for hang checks at context startup.
void EnableGpHangMetrics(void) { SetGpHangMetrics(1); }

// Before each display refresh, check for a stalled graphics chip. Send a diagnostic if the count since
// the last graphics reset is already 4000 before adding this refresh.
// For blinking, count refreshes separately from the last display copy or blink cancellation.
// Starting at refresh five, save the marked loading rectangle once if a blink is pending.
// In each 60-refresh cycle while blinking, fill the rectangle with its first saved pixel at
// refresh 45 and restore the saved picture at refresh 60.
// Unused: a scanline effect would darken alternate rows. The game leaves it off.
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
    // An active blink also limits scanline updates to retraces 0 and 45 modulo 60.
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
    // Restore the saved pixels at remainder 0 and fill from the first pixel at 45.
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
    DCFlushRange(gExternalFrameBuffer.cur,
                 (u32)(gExternalFrameBuffer.bpp * (gExternalFrameBuffer.w * gExternalFrameBuffer.h)));
}

u8 gGxRegisterReset = 1;

// Hooks up the "GX" reset callback the first time only.
void RegisterGxResetOnce(void) {
    if (gGxRegisterReset) {
        gGxRegisterReset = 0;
        RegisterResetCallback(ResetDisplayAndFlush, "GX");
    }
}

// Empty reset hook between clearing the retrace count and copying the display to the frame buffer.
void OnGxReset(void) {}

// Sets the alpha reference to 0 and the alpha test to pass above 0.
void ResetAlphaCompare(void) {
    gGxAlphaRef = 0;
    gGxAppliedAlphaRef = 0;
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_OR, GX_NEVER, 0);
}

// Ignores the index from video mode entry 2. GX selects its render mode separately.
void SetGxVideoModeIndex(u32) {}

// Empty final video shutdown hook called after the texture list is released.
void ShutdownGxVideo(void) {}

// Start video and allocate the display buffer. Request Wii MEM2 memory for temporary drawing data,
// reserve the light sets and give the graphics chip a 3 MiB command buffer. Set up vertex formats,
// the view, model bones, a 640 by 448 shadow mask and the blur texture. Arrange to track display
// refreshes and drawing progress, start background disc checks and show the loading screen.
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
    // Use one 640 by 448 I8 level for shadow alpha and clamp sampling at both edges.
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
    // Render the loading screen before clearing the black frame count and unblanking video.
    RegisterBackgroundTask(drIdle, "drIdle");
    RenderLoadingScreen();
    gBlackFrameCount = 0;
    VISetBlack(FALSE);
    VIFlush();
}

// Empty constructor for 2048 slots. AddLightSet copies the supplied matrix and current lighting into a free slot.
inline GXLightSet::GXLightSet(void) {}

// Tests for a current external frame buffer so disc error handling can decide whether to start video.
int HasCurrentFrameBuffer(void) { return gExternalFrameBuffer.cur != 0; }




// Puts GX in its starting state (from InitializeGraphicsSystem and SetupGraphicsFifo): viewport, pixel format, TEV,
// camera, light and projection defaults; rebinds any gBoundEnvMap and gBoundLightmapTex.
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
    SetGxProjection(0.5f, 1000.0f, DegToRad(90.0f), 1.0f);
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

// Shuts video and GX down (ShutdownSystems calls it): removes drIdle and the retrace callbacks, goes black, waits for
// GXDrawDone and frees the GX memory.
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

// Begin a frame. Reset the vertex format and discard the previous bone commands. Mark textures for
// refresh, clear the light selection and mark the start of new drawing data. Send the commands already
// waiting to the graphics chip and tell the chip to pause after them. Queue the start marker for timing
// and advance the frame count. Restore distance fog if off and the stored fog depth has an absolute
// value greater than the gap between 1 and the next larger single-precision number.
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
    if (!gGxFog.range && !(FAbs(gGxFog.depth) <= FLT_EPSILON)) {
        gGxFog.range = 1;
        gGxFog.dirty = 1;
    }
}

// Aborts the frame and starts GX again with the CPU fifo's own buffer and size, then sets up the graphics context and
// the video mode.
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

// Draw the HOME Menu if open and check for deferred changes to model positions. The shipped models
// leave those queues empty. Mark the end of drawing and make this frame's data available to the graphics
// chip. Wait for the previous draw to finish before letting the chip continue. If the wait exceeds ten
// display refreshes, abort the frame and restart the graphics chip.
void FinishGxFrame(void) {
    DrawHomeMenu();
    s32 used = gDynDataUsed + gDynDataUsageAdjustment;
    gDynDataMaxUsed = MaxI(used, gDynDataMaxUsed);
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

// Begins and finishes a GX frame. The draw wait breaks for FIFO recovery after more than ten retraces.
void WaitGxFrame(void) {
    BeginGxFrame();
    FinishGxFrame();
}

// Clears the retrace count, the light set count and the frame in progress flag, and sets the display and viewport up
// again.
void ResetGraphicsState(void) {
    gGxRetraceCount = 0;
    OnGxReset();
    CopyDisplayToFrameBuffer();
    SetupViewportAndInvalidateCaches();
    gGxLightSetCount = 0;
    gGxFrameInProgress = 0;
}

// Marks every render flag dirty for the next state update outside the shadow alpha pass.
void DirtyAllGxState(void) { gGxDirtyBits = -1; }

// Replaces the pending GX render flags. The state update compares them with the last applied flags.
void SetGxRenderFlags(u32 flags) { gGxRenderFlags = flags; }

// Takes size bytes (rounded up to 32) from the dynamic data buffer; when 0x177000 would be passed it starts again at
// the start of the buffer.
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

// Allocates 0x3000 ground positions from the wrapping draw buffer. Sizes round up to a multiple of 32 bytes.
void* AllocFrameData(u32 size) { return AllocDynData(size); }

// Stores the low 16 bits of the requested blend mode for the next render state update.
void SetBlendMode(u32 blend) { gGxBlendMode = blend; }

// Stores the fog RGB with zero alpha and marks the fog state dirty.
void SetGxFogColor(u8 r, u8 g, u8 b) {
    gGxFog.color = CreateGXColor(r, g, b, 0);
    gGxFog.dirty = 1;
}

// Sets the fog start. With a depth the range mode is on and the end is start + (end - start) / depth; without, the
// end is as given and range mode is off. Stores the depth and marks the fog changed.
void SetFogRange(f32 start, f32 end, f32 depth) {
    gGxFog.start = start;
    if (!(FAbs(depth) <= FLT_EPSILON)) {
        gGxFog.range = 1;
        gGxFog.end = start + (end - start) / depth;
    } else {
        gGxFog.end = end;
        gGxFog.range = 0;
    }
    gGxFog.depth = depth;
    gGxFog.dirty = 1;
}

// Sets the light's alpha and the first TEV color to white with alpha a (0 to 1, as 0 to 255).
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

// Sets the light state's ambient color (alpha 255).
void SetGxAmbientColor(u8 r, u8 g, u8 b) {
    gGxLight.state.amb.r = r;
    gGxLight.state.amb.g = g;
    gGxLight.state.amb.b = b;
    gGxLight.state.amb.a = 0xFF;
    gGxLight.dirty = 1;
}

// Sets the light state's color.
void SetGxLightColor(u8 r, u8 g, u8 b) {
    gGxLight.state.color.r = r;
    gGxLight.state.color.g = g;
    gGxLight.state.color.b = b;
    gGxLight.state.color.a = 0;
    gGxLight.dirty = 1;
}

// Sets the light state's direction and scale.
void SetGxLightDirection(const ValVec3* dir, f32 scale) {
    gGxLight.state.dir = *dir;
    gGxLight.state.scale = scale;
    gGxLight.dirty = 1;
}

// Sets the viewport. When not drawing to a render target, y and h are scaled by 448 / 480 first. Draws the pending
// clear quad before the change.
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

// Sets the screen clear color and whether the color is cleared (on); the depth is always cleared.
void ClearGxScreen(u32 color, u8 on) {
    gGxViewSetup.clearColorOn = on;
    gGxViewSetup.clearDepthOn = 1;
    gGxViewSetup.clearColor = ConvertArgbToGxColor(color);
}

// Sets the near and far planes, the field of view and the zoom (and the fog's near and far to the same planes).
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

// Takes the camera matrix and works out its sideways direction (up crossed with the camera's z axis, at least 0.05
// long before it is made unit length).
void SetGxCamera(const ValMatrix* cam) {
    ProcessDeformQueues();
    gGxCamera = *cam;
    ValVec3 up;
    up.Set(0.0f, 1.0f, 0.0f);
    PSVECCrossProduct(&up, &cam->rot.z, &gGxCameraSide);
    f32 mag = PSVECMag(&gGxCameraSide);
    mag = MaxF(mag, 0.05f);
    f32 inv = 1.0f / mag;
    gGxModelViewDirty = 1;
    ScaleVector(&gGxCameraSide, gGxCameraSide, inv);
}

// Caches the ambient texture pointer during environment map updates and clears it at teardown.
void SetGxAmbientMap(GXTex* p) { gGxAmbientMap = p; }

// Stores the view and the current light state as a light set and returns its number plus 1; 0 when there are already
// 0x800.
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

// Makes light set `set` (the number AddLightSet returned) current: its matrix as the model matrix and its saved light;
// 0 gives the identity model matrix and keeps the light as it is.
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

// Unused: a check inferred from surviving messages would look for a palette or separate opacity image
// on an environment map. The original check is missing and the game's debug printer produces no output.
void GXCheckEnvMap(const char* name, int lut, int alpha) {
    if (lut) {
        DebugPrint("dr: custom envmap with lut data disallowed (%s)", name);
    }
    if (alpha) {
        DebugPrint("dr: custom envmap with alpha obj disallowed (%s)", name);
    }
}

// Unused: the game maps neither the screenshot shortcut nor the movie recording key. A new request
// would save the file name and start capture. Only a request with an announcement would select the first
// tile. Without a selected tile the next display copy would cancel capture. A second request during
// tiled capture would skip the remaining tiles.
void TakeScreenshot(const char* name, int announce) {
    if (gScreenshotTile >= 0) {
        DebugPrint("gx: aborting screenshot...");
        gScreenshotTile = gScreenshotTilesX * gScreenshotTilesY;
        return;
    }
    gScreenshotRunning = 1;
    SafeStrCopy(gScreenshotName, name, 0x100);
    if (announce) {
        DebugPrint("gx: taking %d x %d screenshot!", gScreenshotTilesX * gExternalFrameBuffer.w,
                    gScreenshotTilesY * gExternalFrameBuffer.h);
        gScreenshotTile = 0;
    }
}

// Unused: this reconstructed helper would request a numbered TGA screenshot.
void GXScreenshotNumbered(int n) {
    char name[32];
    sprintf(name, "tmp_screenshot%02d.tga", n);
    TakeScreenshot(name, 1);
}

// Sets how many tiles across and down a screenshot is made of, and whether it is raw.
void SetScreenshotTiles(s32 tx, s32 ty, u8 raw) {
    gScreenshotRaw = raw;
    gScreenshotTilesX = tx;
    gScreenshotTilesY = ty;
}

// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {
// Writes a flag around race frame presentation and mapped dialogs. Nothing reads it in this build.
void fn_802D08C4(u8 on) { lbl_8055FD78 = on; }
}

// Sets GX culling for mode 1 (GX_CULL_FRONT) or 2 (GX_CULL_BACK), else none; SwapCullMode calls it.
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

// Unused: the tile writer would receive the tile position and full image size.
// Its body is empty, so even a successful file open would produce no picture data.
void WriteScreenshotTile(s32 fd, int x, int y, int w, int h) {}

// Unused: for the first tile of a non-raw screenshot, the game would write the full image dimensions
// in an uncompressed 24-bit TGA header, reversing the two bytes of each 16-bit value.
void WriteTgaHeader(s32 fd, int w, int h) {
    TGAHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.xOrigin = 0;
    hdr.yOrigin = 0;
    hdr.width = w;
    hdr.height = h;
    hdr.idLength = 0;
    hdr.colorMapType = 0;
    hdr.imageType = 2;
    hdr.bpp = 0x18;
    hdr.descriptor = 0;
    SwapHalf(&hdr.xOrigin);
    SwapHalf(&hdr.yOrigin);
    SwapHalf(&hdr.width);
    SwapHalf(&hdr.height);
    WriteFileData(fd, &hdr, sizeof(hdr));
}

// Unused: cancelling a capture with no tile selected would do no further work here.
void gxEndScreenshot(void) {}

int gScreenshotFile = -1;  // screenshot file

// Check for a screenshot on each display copy. The game leaves capture off.
// Unused: with a tile selected, capture would advance one tile every third display copy. The first tile
// would open the file and the last would close it. Failure to open the file would cancel capture.
// The tile writer produces no picture data.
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
            WriteTgaHeader(gScreenshotFile, gExternalFrameBuffer.w * gScreenshotTilesX,
                           gExternalFrameBuffer.h * gScreenshotTilesY);
        }
    }
    s32 tile = gScreenshotTile;
    if (tile < gScreenshotTilesX * gScreenshotTilesY) {
        int tx = tile % gScreenshotTilesX;
        int ty = tile / gScreenshotTilesX;
        DebugPrint(" tile %d / %d", tile + 1, gScreenshotTilesX * gScreenshotTilesY);
        WriteScreenshotTile(gScreenshotFile, gExternalFrameBuffer.w * tx, gExternalFrameBuffer.h * ty,
                            gExternalFrameBuffer.w * gScreenshotTilesX, gExternalFrameBuffer.h * gScreenshotTilesY);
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

// Unused: this reconstructed helper would pass four numbers to the silent debug printer.
void GXPrintRow(const f32* v) { DebugPrint(" %5.2f %5.2f %5.2f %5.2f ", v[0], v[1], v[2], v[3]); }

// Sets the viewport to the render mode's frame buffer width and embedded height (with the field jitter when field
// rendering) and invalidates the vertex and texture caches.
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

// Copies the EFB to the external frame buffer and shows it next (black while gBlackFrameCount counts down); runs
// TakeGxScreenshot first and marks all GX state dirty.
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

// Turns the matrix into a 3 by 4 one, with the z row negated.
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

// Pass 0 draws what passes alpha at the reference or below, with the z test on and no z write; pass 1 draws what is
// above it, with z writes.
void SetAlphaPassState(int pass) {
    if (pass == 0) {
        GXSetAlphaCompare(GX_LEQUAL, gGxAlphaRef, GX_AOP_OR, GX_NEVER, 0);
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    } else if (pass == 1) {
        GXSetAlphaCompare(GX_GREATER, gGxAlphaRef, GX_AOP_OR, GX_NEVER, 0);
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    }
}

// Maps the blend factors 8 and 9 to 2 and 3; others stay.
int ConvertBlendMode(int f) {
    switch (f) {
    case 8:
        return 2;
    case 9:
        return 3;
    }
    return f;
}

// Sets the blend: none, or the factors from the high and low byte of the blend mode.
static inline void ApplyBlend(void) {
    if (gGxBlendMode == kBlendNone) {
        GXSetBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ZERO, GX_LO_NOOP);
    } else {
        int hi = gGxBlendMode >> 8;
        int lo = gGxBlendMode & 0xFF;
        GXSetBlendMode(GX_BM_BLEND, (GXBlendFactor)(ConvertBlendMode(hi)), (GXBlendFactor)(ConvertBlendMode(lo)),
                       GX_LO_NOOP);
    }
}

// The color with r, g and b scaled by s and the alpha kept.
static inline GXColor ScaleColor(const GXColor& c, f32 s) {
    GXColor out;
    out.r = (int)(s * c.r);
    out.g = (int)(s * c.g);
    out.b = (int)(s * c.b);
    out.a = c.a;
    return out;
}

// Leave pending changes alone while drawing the shadow mask. Otherwise update
// depth testing and writes, colour and alpha writes, blending and texture colours
// where settings changed or need reloading. Then check the alpha threshold,
// blend mode, bone colour, fog, main light and choice of lit or vertex colours.
void UpdateRenderState(void) {
    if (gShadowAlphaPass) {
        return;
    }
    u32 f = gGxRenderFlags;
    u32 d = gGxDirtyBits | (f ^ gGxLastFlags);
    gGxDirtyBits = 0;
    // Apply changed render-flag bits (Z mode, color/alpha masks, TEV color, dst alpha, and blend).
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
            GXSetTevColor(GX_TEVREG1, *(GXColor*)&gGxTevColor2);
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
    // Flush pending alpha-compare, blend-mode, bone-color, and fog state updates to GX.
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
        GXSetFog(gGxFog.range ? GX_FOG_PERSP_LIN : GX_FOG_NONE, gGxFog.color, gGxFog.start, gGxFog.end, gGxFog.nearZ,
                 gGxFog.farZ);
    }
    // Upload directional light parameters and toggle hardware lighting channel control when dirty.
    if (gGxLight.dirty) {
        gGxLight.dirty = 0;
        GXColor w = CreateGXColor(0xFF, 0xFF, 0xFF, 0xFF);
        GXColor k = CreateGXColor(0, 0, 0, 0xFF);
        ValVec3 p;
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

// When the view changes, use the aspect ratio and zoom to calculate the vertical field of view.
// Unused: a screenshot would narrow the screen view to the current tile when drawing to the display.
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
    C_MTXPerspective(m, fovy / DegToRad(1.0f), aspect, gGxViewSetup.nearZ, gGxViewSetup.farZ);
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

// When the viewport has changed, sets it and the scissor to it.
void UpdateViewportSettings(void) {
    if (!gGxViewSetup.vpDirty) {
        return;
    }
    gGxViewSetup.vpDirty = 0;
    if (gRenderMode->field_rendering) {
        GXSetViewportJitter(gGxViewSetup.vx, gGxViewSetup.vy, gGxViewSetup.vw, gGxViewSetup.vh, 0.0f, 1.0f,
                            VIGetNextField());
    } else {
        GXSetViewport(gGxViewSetup.vx, gGxViewSetup.vy, gGxViewSetup.vw, gGxViewSetup.vh, 0.0f, 1.0f);
    }
    GXSetScissor((u32)gGxViewSetup.vx, (u32)gGxViewSetup.vy, (u32)gGxViewSetup.vw, (u32)gGxViewSetup.vh);
    ResetVertexFormatState();
}

// Set the highlight colour and direction. The caller supplies the camera-to-model vector, already
// divided by its length or by 0.001, whichever is larger. Add the light direction, negate the sum and
// divide by the length of the sum, using at least 0.001. This gives the half vector used to aim the highlight.
// Reverse the z component of both the light direction and the half vector for the graphics chip.
// The radius controls how quickly the highlight falls off.
void SetupLightWithDirection(GXLightObj* l, const ValVec3* pos, const ValVec3* cam, GXColor color, f32 radius) {
    GXInitLightColor(l, color);
    ValVec3 d;
    AddVec3(&d, *pos, *cam);
    f32 mag = PSVECMag(&d);
    mag = MaxF(mag, 0.001f);
    f32 inv = -1.0f / mag;
    ScaleVector(&d, d, inv);
    GXInitSpecularDirHA(l, cam->x, cam->y, -cam->z, d.x, d.y, -d.z);
    GXInitLightAttn(l, 0.0f, 0.0f, 1.0f, radius / 2.0f, 0.0f, 1.0f - radius / 2.0f);
}

// Use the second colour channel for highlights from the directional light.
// Unused: point lights would replace the directional light with one highlight source per point.
// The point light count stays at zero.
void SetupGxLights(void) {
    ValVec3 d;
    SubtractVec3(&d, gGxModelMatrix.pos, gGxCamera.pos);
    f32 mag = PSVECMag(&d);
    mag = MaxF(mag, 0.001f);
    f32 inv = 1.0f / mag;
    gGxLightCount = 0;
    ScaleVector(&d, d, inv);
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
        SetupLightWithDirection(gGxLightObjs, &d, &gGxLight.state.dir,
                                ScaleColor(gGxLight.state.color, gGxLight.state.scale), 64.0f);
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

// Loads texture matrix 1: u is half of minus the y components of the model's x, y and z axes, plus 0.5; v is the
// constant 0.5.
void LoadVerticalTexMatrix(void) {
    f32 m[2][4] = {{0.0f, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 0.0f, 0.5f}};
    m[0][0] = 0.5f * -gGxModelMatrix.rot.x.y;
    m[0][1] = 0.5f * -gGxModelMatrix.rot.y.y;
    m[0][2] = 0.5f * -gGxModelMatrix.rot.z.y;
    GXLoadTexMtxImm(m, GX_TEXMTX1, GX_MTX_2x4);
}

// When the model or view needs updating, transform positions into camera space. Rotate surface normals
// with the model, without moving them. For reflections aimed from the camera at the model, transform
// normals with the inverse transpose of the model in that view. Surface format 0x10 also uses the
// vertical component of the normal to sample the ambient map. For textures placed by surface normals
// and for reflections multiplied into the surface colour, take the first two rows of the transposed
// model rotation, halve the results and add one half. For shiny highlights, set up the lighting.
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

// Does the clear ClearGxScreen asked for, if any: a viewport-sized quad near the far plane in the clear colour,
// writing colour (clearColorOn) and z (clearDepthOn); then clears the flags and marks the GX state dirty.
void DrawGxClearQuad(void) {
    if (!gGxViewSetup.clearColorOn && !gGxViewSetup.clearDepthOn) {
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
    GXSetColorUpdate(gGxViewSetup.clearColorOn);
    GXSetAlphaUpdate(gGxViewSetup.clearColorOn);
    GXSetZMode(GX_TRUE, GX_ALWAYS, gGxViewSetup.clearDepthOn);
    GXSetFog(GX_FOG_NONE, gGxFog.color, 0.0f, 0.0f, 0.0f, 0.0f);
    GXSetNumTevStages(1);
    GXSetNumTexGens(0);
    GXSetTevColor(GX_TEVREG0, gGxViewSetup.clearColor);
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
    gGxViewSetup.clearDepthOn = 0;
    gGxViewSetup.clearColorOn = 0;
    DirtyAllGxState();
    gGxViewSetup.dirty = 1;
    UpdateGxProjection();
    gGxTexState.dirty = 1;
    gGxModelViewDirty = 1;
    gGxLight.dirty = 1;
    gGxFog.dirty = 1;
    ResetVertexFormatState();
}

// Brings the projection, viewport, clear quad and render state up to date.
void UpdateGxDrawState(void) {
    UpdateGxProjection();
    UpdateViewportSettings();
    DrawGxClearQuad();
    UpdateRenderState();
}

// Turns off the indirect stages and makes the 4 TEV stages direct.
void ResetGxIndirectStages(void) {
    GXSetNumIndStages(0);
    for (int i = 0; i < 4; i++) {
        GXSetTevDirect((GXTevStageID)i);
    }
}

// For ordinary textures and additive reflections, multiply the base image by the lighting or vertex
// colour unless the texture calls for the base image alone. A separate opacity image, when present,
// multiplies the resulting opacity in either case.
// Unused: unless the base image alone was requested, a light map would take the place of the lighting
// or vertex colour. No shipped model surface selects a light map here.
// Unused: a second environment image would mix in by its own opacity. Nothing selects that image.
// Unused: a distortion image would shift the base texture and turn on alpha blending here. Water sets
// up its own ripples for the water draw and clears the distortion afterwards.
void SetupTextureEffectStages(void) {
    u8 lmap = gGxTexState.lmap;
    u8 envA;
    u8 base2;
    base2 = gGxTexState.base2;
    envA = gGxTexState.envA;
    int stage = 0;
    int alphaOnly = (gGxRenderFlags >> 6) & 1;
    int coord = 0;
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, (u32)(gGxTexState.texMtx ? 0x1E : 0x3C), GX_FALSE,
                      GX_PTIDENTITY);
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
        // Fill the two alpha inputs in priority order from texture, A0 and unlit raster alpha, then pad with konst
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
    // Indirect texturing forces two coordinate generators and redefines the second one from position
    if (gGxTexState.ind) {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_NOOP);
        GXSetNumIndStages(1);
        GXSetTevIndirect(GX_TEVSTAGE0, GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_ST, GX_ITM_0, GX_ITW_OFF, GX_ITW_OFF, GX_FALSE,
                         GX_FALSE, GX_ITBA_OFF);
        GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD1, GX_TEXMAP2);
        GXSetNumTexGens(2);
        GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX1, GX_FALSE, GX_PTIDENTITY);
        gTevCleanup = ResetGxIndirectStages;
    }
}

// Sets one color channel (color 1 with no lighting) and the TEV swap modes.
void SetupChannelOne(void) {
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    ResetSpecularTevSwap();
}

// Outside the shadow alpha pass, compares all texture state bytes to decide whether to repeat setup.
static inline bool TexChanged(void) { return memcmp(&gGxAppliedTexState, &gGxTexState, sizeof(TexState)) != 0; }

// Outside the shadow mask pass, undo the previous texture effect as needed and set up the new effect
// when texture settings change. Check for a pending model or view change even during the mask pass
// or when the texture settings match.
void ApplyGxTexState(void) {
    if (!gShadowAlphaPass && TexChanged()) {
        if (gTevCleanup) {
            gTevCleanup();
            gTevCleanup = 0;
        }
        switch (gGxTexState.mode) {
        case 1:
            gGxModelViewDirty = 1;
            SetupNormalTexGenTev();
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
                SetupEnvIndirectTev();
                gTevCleanup = ResetTevSwapTableAndIndirect;
            }
            break;
        case 4:
            SetupGxLights();
            SetupSpecularTev();
            gTevCleanup = SetupChannelOne;
            gGxModelViewDirty = 1;
            break;
        case 3:
            if (gGxBlendMode == kBlendAdd) {
                SetupTextureEffectStages();
            } else {
                if (gGxTexState.base2) {
                    SetupTexEnvIndirectBase2Tev();
                    gTevCleanup = ResetTevSwap012AndIndirect;
                } else {
                    SetupTexEnvIndirectTev();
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

// Returns the current light direction by address for shadow volume extrusion in model space.
ValVec3* GetGxLightDir(void) { return &gGxLight.state.dir; }

// Returns the active video mode for sizing the glare buffer and setting the HOME menu viewport and scissor.
GXRenderModeObj* GetGxRenderMode(void) { return gRenderMode; }

// Works out the inverse of the camera's matrix (its transpose, and the position turned and negated) and selects
// position matrix 0.
void InvertCameraMatrix(void) {
    const ValMatrix* m = &gGxCamera;
    ValMatrix* out = &gGxInverseCamera;
    out->rot = m->rot;
    out->rot.Transpose();
    MulVecT(&out->pos, &m->pos, &m->rot);
    ScaleVector(&out->pos, out->pos, -1.0f);
    GXSetCurrentMtx(GX_PNMTX0);
}

// Loads the matrix, relative to the camera, as position matrix slot (slot 0 also marks the model view as changed and
// drops the light set).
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

// Loads an unbatched ground model's transform relative to the camera into GX position matrix slot zero.
void LoadGxPosMtx0(const ValMatrix* m) { LoadGxPositionMatrix(m, 0); }

// Waits for the drawing to be done, gives the external frame buffer's size and holds it.
u16* GetFramebuffer(s32* w, s32* h) {
    GXDrawDone();
    VIFlush();
    gExternalFrameBuffer.hold = 1;
    *w = gExternalFrameBuffer.w;
    *h = gExternalFrameBuffer.h;
    return gExternalFrameBuffer.cur;
}

// Releases the hold, makes the external frame buffer the next one shown, waits for a retrace and shows the picture
// (the screen is no longer black).
void UpdateFrameBuffer(void) {
    gExternalFrameBuffer.hold = 0;
    DCFlushRange(gExternalFrameBuffer.cur,
                 (u32)(gExternalFrameBuffer.bpp * (gExternalFrameBuffer.w * gExternalFrameBuffer.h)));
    VISetNextFrameBuffer(gExternalFrameBuffer.cur);
    VIFlush();
    VIWaitForRetrace();
    VISetBlack(FALSE);
    gExternalFrameBuffer.cur = gExternalFrameBuffer.buf;
}

// Sets or clears mask 0x10 in the pending render flags to control alpha writes without changing the other flags.
void SetGxAlphaUpdate(int on) { gGxRenderFlags = on ? gGxRenderFlags | 0x10 : gGxRenderFlags & ~0x10; }

// Saves the destination alpha and enables it in GX with the supplied value, even for zero.
void SetDestinationAlpha(u8 a) {
    gGxDestinationAlpha = a;
    GXSetDstAlpha(GX_TRUE, a);
}

// Loads indirect texture matrix 0 with 0.5 on the diagonal, zeros elsewhere and exponent 1.
void SetHalfIndTexMtx(void) {
    f32 m[2][3] = {{0.5f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f}};
    GXSetIndTexMtx(GX_ITM_0, m, 1);
}

// Stores the elevation-selected sky texture for indirect sampling on unit 5, or clears the pointer at teardown.
void SetBoundEnvMapTex(GXTex* p) { gBoundEnvMapTex = p; }

// Returns the ambient map's GX texture object for texture unit 7 in the indirect environment pass.
GXTexObj* GetAmbientMapTexObj(void) { return &gGxAmbientMap->obj; }

// Returns the bound environment map's GX texture object for the environment sample on texture unit 6.
GXTexObj* GetEnvMapTexObj(void) { return &gBoundEnvMap->obj; }

// Supplies unit 6 with the environment map for the non-additive three-stage path with separate base alpha.
GXTexObj* gxGetThreeStageEnvMap(void) { return GetEnvMapTexObj(); }

// Supplies unit 6 with the environment map for the non-additive two-stage path without separate base alpha.
GXTexObj* gxGetTwoStageEnvMap(void) { return GetEnvMapTexObj(); }

// Sets the indirect texture matrix and returns the GX texture object in the bound environment map.
GXTexObj* PrepareIndirectEnvMapTexture(void) {
    SetHalfIndTexMtx();
    return &gBoundEnvMapTex->obj;
}

// Sets indirect matrix 0 and returns the sky map for unit 5 of the ambient environment pass.
GXTexObj* gxPrepareAmbientIndirectMap(void) { return PrepareIndirectEnvMapTexture(); }

// Prepares indirect matrix 0 and supplies the sky texture on unit 5 for the two-stage environment pass.
GXTexObj* gxPrepareTwoStageIndirectMap(void) { return PrepareIndirectEnvMapTexture(); }

// Prepares indirect matrix 0 and supplies the sky texture on unit 5 for the three-stage environment pass.
GXTexObj* gxPrepareThreeStageIndirectMap(void) { return PrepareIndirectEnvMapTexture(); }

// Unused: the alternate reflection effect would take its image from texture unit 7. The game neither
// selects that effect nor supplies the image.
GXTexObj* gxGetEnvATexture(void) { return &gGxEnvATexture->obj; }

// Applies the blend mode and notes it as the applied one.
void ApplyGxBlendMode(void) {
    ApplyBlend();
    gGxAppliedBlendMode = gGxBlendMode;
    gGxTexState.dirty = 1;
}

// Starts the shadow alpha pass for BeginShadowAlphaDraw: alpha-only writes with TEV alpha 4, z test GEQUAL with no z
// update; UpdateRenderState does nothing while gShadowAlphaPass is set. Ignores its argument; returns 1.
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

// Leave the shadow mask pass and mark textures and drawing settings for refresh. Allow both sides of
// faces to show. Start by multiplying the texture by the colour from lighting or the vertices.
void SetupRenderState(void) {
    gGxTexState.dirty = 1;
    DirtyAllGxState();
    gShadowAlphaPass = 0;
    GXSetCullMode(GX_CULL_NONE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
}

// Puts GX back around direct GX work (such as EndGroundDraw, EndGlare and RenderBinkMovie), resetting state such as the
// alpha compare, texture coordinates and TEV stage 0, and marks the cached state dirty so it is sent again.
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

// Draw a rectangle over the current view in 640 by 480 screen coordinates. The fraction of the texture
// width used is the view width divided by 640. Multiply that fraction by the view height divided by 448
// to get the fraction of the texture height used. Request a fresh perspective and model view for later draws.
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

// Copies the viewport's EFB alpha into gShadowAlphaBuffer, then blends color over the screen wherever that alpha is
// above 0 (EndShadowAlphaDraw calls it with gShadowAlphaColor).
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

// Frees all 0x40 visibility tests and empties the queue.
void ResetVisTests(void) {
    for (int i = 0; i < 0x40; i++) {
        gVisTests.tests[i].used = 0;
        gVisTests.tests[i].hit = 0;
    }
    gVisTests.count = 0;
}

// A visibility test still in use is fatal.
void AssertNoActiveVisibilityTests(void) {
    VisTest* t = gVisTests.tests;
    for (int i = 0; i < 0x40; i++) {
        if (t->used) {
            GamePanic("visibility test still in use");
        }
        t++;
    }
}

// Compare each queued point with the depth at its pixel. Count a hit only if the
// point is strictly nearer, then empty the queue.
void ResolveVisTests(void) {
    for (int i = 0; i < gVisTests.count; i++) {
        VisTest* t = gVisTests.queue[i];
        u32 z;
        GXPeekZ((u16)t->x, (u16)t->y, &z);
        t->hit = t->z < z;
    }
    gVisTests.count = 0;
}

// Takes a free visibility test with vis 0 and the rate UpdateVisTest eases vis by; panics when all 0x40 are in use. The
// first argument is ignored (sunflare.cpp passes the sun sprite's texture).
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

// Marks the sun sprite's visibility test slot free for reuse without deleting the pooled object.
void FreeVisTest(VisTest* t) { t->used = 0; }

// Move visibility a fraction of the way toward full for a previous hit or zero for a miss. For an
// off-screen point, clear the hit for next time but still use the previous result for this step. Queue a point
// inside the 640 by 448 picture if fewer than 64 tests are waiting. Count the point as visible at or
// above 2/255 of full visibility, even while fading out.
int UpdateVisTest(VisTest* t, const ValVec3* p) {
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
        t->z = (u32)(16777215.0f + 16777215.0f * ((z * (-n / range) - f * n / range) / -z));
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

// Runs but does nothing: the single-view sun draw reaches this empty step when the sun is visible.
// The graphics chip's end marker settles the depth tests. Drawing the sun multiplies its opacity by
// the visibility reached so far.
void DrawVisibilityTest(void*) {}

// Draws a quad whose corners are c plus or minus r * a and c plus or minus r * b (a diamond), with the color's alpha
// times the test's vis.
void DrawVisTestQuad(VisTest* t, f32 r, const ValVec3* c, const ValVec3* a, const ValVec3* b, u32 color) {
    int alpha = t->vis * (color >> 24);
    u32 col = (alpha << 24) | (color & 0xFFFFFF);
    u16 i[6] = {0, 1, 2, 1, 2, 3};
    TVtx v[4];
    AddScaledVec3(&v[0].pos, *c, *a, r);
    AddScaledVec3(&v[1].pos, *c, *b, r);
    AddScaledVec3(&v[2].pos, *c, *b, -r);
    AddScaledVec3(&v[3].pos, *c, *a, -r);
    v[0].color = v[1].color = v[2].color = v[3].color = col;
    v[0].u = v[2].u = 0.0f;
    v[1].u = v[3].u = 1.0f;
    v[0].v = v[1].v = 0.0f;
    v[2].v = v[3].v = 1.0f;
    DrawColVtxTriangles(v, 4, i, 6);
}

// Clears the fog range flag and marks fog dirty. Frame start can restore it when depth exceeds the tolerance.
void ClearGxFogRange(void) {
    gGxFog.range = 0;
    gGxFog.dirty = 1;
}

// Selects texture matrix 0 for the first texture coordinate during the three surf wave draws.
void EnableTextureMatrix(void) { gGxTexState.texMtx = 1; }

// Switches the first texture coordinate back to the identity after drawing the surf waves.
void DisableTextureMatrix(void) { gGxTexState.texMtx = 0; }

// Loads a 2-by-4 texture matrix into the GX slot numbered 0x1E plus three times the supplied index.
void LoadTextureMatrix(int i, const f32 m[2][4]) { GXLoadTexMtxImm(m, (u32)(i * 3 + 0x1E), GX_MTX_2x4); }

// Reports the first overflow and every 64th after it, counts it and clears the overflow and the break point.
void HandleGxFifoOverflow(void) {
    static s32 overflows;
    if ((overflows & 0x3F) == 0) {
        OSReport(" gx: overflowed GX FIFO! (%d)\n", overflows);
    }
    overflows++;
    GXResetOverflowCount();
    GXDisableBreakPt();
}

// Loads the texture as the indirect one (map 2), with the matrix scaling u and v and the exponent scale.
void SetIndirectTexture(GXTex* tex, f32 u, f32 v, int scale) {
    gGxTexState.ind = 1;
    GXLoadTexObj(&tex->obj, GX_TEXMAP2);
    f32 m[2][3] = {{u, 0.0f, 0.0f}, {0.0f, v, 0.0f}};
    GXSetIndTexMtx(GX_ITM_0, m, (s8)scale);
}

// Clears the indirect flag if ripples ran. EndWaterMaterial disables indirect stages and resets stage 0 to direct.
void ClearIndirectTexture(void) { gGxTexState.ind = 0; }

// Cancel any pending or active blink and restart the blink refresh count.
// Unused: turning on the scanline effect here would darken alternate rows. The game always leaves it off.
void SetScanlineEffect(u8 on) {
    gScanlineEffect = on;
    gGxRetracesSinceFlip = 0;
    gGxBlink.active = 0;
    gGxBlink.pending = 0;
}

// Tests for a nonnegative screenshot tile. No shipped input starts tiled capture, so this stays false.
int IsTakingScreenshot(void) { return gScreenshotTile >= 0; }

// Selects no blending on a tree texture change during single-view environment capture in mode 2.
void SetGxBlendMode(u16 blend) { gGxBlendMode = blend; }

// Unused: the reconstructed heap cleanup would destroy the heap, halting the game if any allocations
// were still in use.
static void HeapDelete(SimpleHeap* h) { delete h; }
// Unused: the reconstructed memory request would round the byte count up for alignment and return
// space from the smallest free block large enough to fit. An active heap would halt the game on failure.
static void* HeapAlloc(SimpleHeap* h, u32 n) { return h->Alloc(n); }
