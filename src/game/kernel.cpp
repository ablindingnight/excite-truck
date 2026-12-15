// Kernel (0x802E1728-0x802E3028): the program entry, system init/shutdown order, stack overrun guard,
// millisecond/microsecond clocks, the reset/power-off path with its veto callbacks, and the overlay that
// draws a planar YUV(A) video frame through indirect texturing (two colour-ramp lookup textures turn the
// chroma planes into RGB). Names are guesses apart from the strings.
// KernelInit's bring-up order: OS, memory, files, save storage, pads, SPU, MP3, GX, HOME menu.
// DrawVideoFrame is the YUV movie frame overlay; "check_stack" is the stack guard.
// Talks to: app, mem, file, bg, rmemcard, strmfile, gx.
#include "game/common.h"
#include "game/kernel.h"
#include "game/discerr.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/GX/GXTypes.h>
#include <revolution/GX/GXVert.h>
#include <revolution/GX/GXAttr.h>
#include <revolution/GX/GXBump.h>
#include <revolution/GX/GXGeometry.h>
#include <revolution/GX/GXLight.h>
#include <revolution/GX/GXPixel.h>
#include <revolution/GX/GXTev.h>
#include <revolution/GX/GXTexture.h>
#include <revolution/GX/GXTransform.h>
#include <revolution/OS/OS.h>
#include <revolution/OS/OSCache.h>
#include <revolution/OS/OSError.h>
#include <revolution/OS/OSReset.h>
#include <revolution/OS/OSTime.h>
#include <revolution/VI/vi.h>

extern "C" {
void* radmalloc(u32 bytes);  // allocate
void radfree(void* allocation);
int DVDCancelAll(void);
void __WPADShutdown(void);
s32 WPADGetStatus(void);
void RegisterBackgroundTask(void (*cb)(void), const char* name);
void RemoveBackgroundFunction(void (*cb)(void));
int IsResetRequested(void);

}

// GXColor: the SDK's.

// GXColorS10: the SDK's.


int ParseCommandLine(const char* cmd);
void AppMain(void);



// GXTexObj: the SDK's.

// Textures of one frame buffer: luma, the two chroma planes and alpha.
struct VidTexSet {
    GXTexObj y;  // offset 0x0
    GXTexObj u;  // offset 0x20
    GXTexObj v;  // offset 0x40
    GXTexObj a;  // offset 0x60
};

struct VidPlane {
    s32 on;     // offset 0x0
    void* buf;  // offset 0x4
    u32 width;  // offset 0x8
};

struct VidFrame {
    VidPlane y;  // offset 0x0
    VidPlane u;  // offset 0xC
    VidPlane v;  // offset 0x18
    VidPlane a;  // offset 0x24
};

struct VidInfo {
    s32 count;       // offset 0x0
    u32 width;       // offset 0x4
    u32 height;      // offset 0x8
    u32 cwidth;      // offset 0xC
    u32 cheight;     // offset 0x10
    s32 cur;         // offset 0x14
    VidFrame frames[2];  // offset 0x18
};

struct Video {
    VidTexSet tex[2];   // offset 0x0
    VidInfo info;       // offset 0x100
    void* mem;          // offset 0x178
    u32 frameSize;      // offset 0x17C
    u32 rampW[2];       // offset 0x180
    u32 rampW2[2];      // offset 0x188
    GXTexObj ramp1;     // offset 0x190
    GXTexObj ramp2;     // offset 0x1B0
    s32 busy[2];        // offset 0x1D0
};

struct KDate {
    u16 year;   // offset 0x0
    u16 month;  // offset 0x2
    u16 day;    // offset 0x4
    u16 hour;   // offset 0x6
    u16 min;    // offset 0x8
    u16 sec;    // offset 0xA
    s32 msec;   // offset 0xC
    s32 wday;   // offset 0x10
};

struct KCalendar {
    s32 sec, min, hour, mday, mon, year, wday, yday, msec, usec;
};

struct KStack {
    s32 size;     // offset 0x0
    u32* top;     // offset 0x4
    u32* bottom;  // offset 0x8
};

struct KError {
    u16 code;
    const char* name;
    void (*handler)(void);
};

static KError gKernelErrors[] = {
    {2, "DSI", 0},
};

namespace {
extern const f32 gVideoIndTexMtx[2][3];
extern const f32 gVideoIdentityTexMtx[2][4];
}

s64 gStartTime;  // clock start
s32 gResetCallbackCount;  // reset callbacks
static f32 gVideoLumaTexMtx[2][4];
static f32 gVideoChromaTexMtx[2][4];
static KStack gStackCheckState;
static int (*gResetCallbacks[16])(int, int);
static const char* gResetCallbackNames[16];

extern "C" {

void FreeVideoMemory(Video* video) {
    if (video->mem) {
        radfree(video->mem);
        video->mem = 0;
    }
}

u32 NextPowerOfTwo(u32 x) { return 1 << (32 - __cntlzw(x)); }

// A colour ramp: column k holds (k - 128, row - 128) in its two channels.
void FillVideoRampRows(u8* dst, u32 w, u32 pitch) {
    u8* p;
    const u32 columns = w >> 3;
    int a;
    int b;
    int k;
    int row;
    a = 0;
    b = 0;
    for (row = 0; row < 4; row++) {
        for (k = 0; k < columns; k++) {
            p = &dst[(k + row * pitch) * 2];
            p[0] = a - k + 0x80;
            p[1] = b - row + 0x80;
            if (++b == 4) {
                b = 0;
                a++;
            }
        }
    }
}

// Swizzles linear rows into 4-row tiles of 8 bytes.
void SwizzleRowsToTiles(u8* dst, const u8* src, int w, u32 h, int bpp) {
    u32 k;
    u32 y;
    u32 pitch;
    u32 cols;
    u32 rows;
    int out;
    out = 0;
    pitch = w * bpp;
    rows = h >> 2;
    cols = pitch >> 3;
    for (y = 0; y < rows; y++) {
        const u32 row = y * 4;
        for (k = 0; k < cols; k++) {
            for (int r = 0; r < 4; r++) {
                const u32* p = (const u32*)(src + (row * pitch + k * 8) + pitch * r);
                ((u32*)(dst + out))[r * 2] = p[0];
                ((u32*)(dst + out))[r * 2 + 1] = p[1];
            }
            out += 0x20;
        }
    }
}

int InitVideoTexObj(u32 w, u32 h, int fmt, int wrap, GXTexObj* obj, void* image) {
    GXInitTexObj((GXTexObj*)obj, (void*)image, (u16)w, (u16)h, (GXTexFmt)fmt, (GXTexWrapMode)wrap, (GXTexWrapMode)wrap, (GXBool)0);
    GXInitTexObjLOD((GXTexObj*)obj, (GXTexFilter)0, (GXTexFilter)0, 0.0f, 0.0f, 0.0f, (GXBool)0, (GXBool)0, (GXAnisotropy)0);
    return 1;
}

u32 AlignUpTo128(u32 n) { return (n + 0x7F) & ~0x7F; }

u32 GetVideoTileCount(u32 w) {
    u32 n = ((w >> 3) + 3) & ~3;
    if (n & (n - 1)) {
        return NextPowerOfTwo(n);
    }
    return n;
}

u32 BuildVideoRampTexture(u8* buf, GXTexObj* obj, u32* outW, u32* outH, u32 w) {
    u8 tmp[0x800];
    u32 n = GetVideoTileCount(w);
    *outW = n;
    *outH = 4;
    u32 size = AlignUpTo128(n << 3);
    FillVideoRampRows(tmp, w, n);
    SwizzleRowsToTiles(buf, tmp, n, 4, 2);
    DCFlushRange((const void*)buf, (u32)size);
    InitVideoTexObj(n, 4, 3, 1, obj, buf);
    return size;
}

void BuildVideoRampTextures(Video* video, u8* buf) {
    u32 size = BuildVideoRampTexture(buf, &video->ramp1, &video->rampW[0], &video->rampW[1], video->info.width);
    BuildVideoRampTexture(buf + size, &video->ramp2, &video->rampW2[0], &video->rampW2[1], video->info.cwidth);
}

void CalculateVideoBufferOffsets(VidInfo* i, u32* offU, u32* offV, u32* offA, u32* frame, u32* ramps, u32* lumaW, u32* chromaW) {
    u32 wy;
    if (i->frames[0].y.on) {
        wy = i->width;
    } else {
        wy = 0;
    }
    u32 wa;
    if (i->frames[0].a.on) {
        wa = i->width;
    } else {
        wa = 0;
    }
    u32 wc;
    if (i->frames[0].u.on) {
        wc = i->cwidth;
    } else {
        wc = 0;
    }
    u32 h = i->height;
    u32 ch = i->cheight;
    u32 sy = AlignUpTo128(wy * h);
    u32 sa = AlignUpTo128(wa * h);
    u32 sc = AlignUpTo128(wc * ch);
    u32 r2 = AlignUpTo128(GetVideoTileCount(i->cwidth) << 3);
    u32 r1 = AlignUpTo128(GetVideoTileCount(i->width) << 3);
    *ramps = r1 + r2;
    u32 ya = sy + sa;
    *offA = sy;
    *offU = ya;
    *offV = sc + ya;
    *frame = ya + sc * 2;
    *lumaW = wy | wa;
    *chromaW = wc;
}

int AllocateVideoFrames(Video* video) {
    u32 offU, offV, offA, frame, ramps, lumaW, chromaW;
    CalculateVideoBufferOffsets(&video->info, &offU, &offV, &offA, &frame, &ramps, &lumaW, &chromaW);
    void* mem = radmalloc(ramps + frame * video->info.count + 0x7F);
    if (mem) {
        video->mem = mem;
        u8* p = (u8*)(((u32)mem + 0x7F) & ~0x7F);
        for (int k = 0; k < video->info.count; k++) {
            if (video->info.frames[k].y.on) {
                video->info.frames[k].y.buf = p;
                video->info.frames[k].y.width = lumaW;
                if (!InitVideoTexObj(lumaW, video->info.height, 1, 0, &video->tex[k].y, p)) {
                    goto fail;
                }
            }
            if (video->info.frames[k].u.on) {
                video->info.frames[k].u.buf = p + offU;
                video->info.frames[k].u.width = chromaW;
                if (!InitVideoTexObj(chromaW, video->info.cheight, 1, 0, &video->tex[k].u, p + offU)) {
                    goto fail;
                }
            }
            if (video->info.frames[k].v.on) {
                video->info.frames[k].v.buf = p + offV;
                video->info.frames[k].v.width = chromaW;
                if (!InitVideoTexObj(chromaW, video->info.cheight, 1, 0, &video->tex[k].v, p + offV)) {
                    goto fail;
                }
            }
            if (video->info.frames[k].a.on) {
                video->info.frames[k].a.buf = p + offA;
                video->info.frames[k].a.width = lumaW;
                if (!InitVideoTexObj(lumaW, video->info.height, 1, 0, &video->tex[k].a, p + offA)) {
                    goto fail;
                }
            }
            p += frame;
        }
        video->frameSize = frame;
        BuildVideoRampTextures(video, p);
        return 1;
    }
fail:
    FreeVideoMemory(video);
    return 0;
}

void DrawVideoFrame(Video* video, u32 w, u32 h, f32 x, f32 y, f32 sx, f32 sy, f32 alpha) {
    int hasAlpha;
    int a;
    if (alpha >= 0.99f) {
        a = 0xFF;
    } else if (alpha <= 0.01f) {
        a = 0;
    } else {
        // A two-statement branch: IRO does not fold this if/else into a ?:, so 0.01f is pooled before 0.5f/255.0f.
        f32 scaled = 0.5f + 255.0f * alpha;
        a = (int)scaled;
    }
    // The target branches (beq; li 1; b; li 0); every if/else or ?: form becomes branch-free (neg/or/srwi) here.
    // A switch with default first reproduces it; the original may have switched on a related format value.
    switch ((u32)video->info.frames[0].a.buf) {
    default:
        hasAlpha = 1;
        break;
    case 0:
        hasAlpha = 0;
        break;
    }
    video->busy[video->info.cur] = 1;
    GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)9, (GXCompCnt)1, (GXCompType)3, (u8)0);
    GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)11, (GXCompCnt)1, (GXCompType)5, (u8)0);
    GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)13, (GXCompCnt)1, (GXCompType)4, (u8)0);
    GXSetVtxAttrFmt((GXVtxFmt)0, (GXAttr)14, (GXCompCnt)1, (GXCompType)4, (u8)0);
    GXClearVtxDesc();
    GXLoadTexObj((const GXTexObj*)&video->tex[video->info.cur].y, (GXTexMapID)0);
    GXLoadTexObj((const GXTexObj*)&video->ramp1, (GXTexMapID)1);
    GXLoadTexObj((const GXTexObj*)&video->ramp2, (GXTexMapID)2);
    GXLoadTexObj((const GXTexObj*)&video->tex[video->info.cur].u, (GXTexMapID)3);
    GXLoadTexObj((const GXTexObj*)&video->tex[video->info.cur].v, (GXTexMapID)4);
    GXSetVtxDesc((GXAttr)9, (GXAttrType)1);
    GXSetVtxDesc((GXAttr)11, (GXAttrType)1);
    GXSetVtxDesc((GXAttr)13, (GXAttrType)1);
    GXSetVtxDesc((GXAttr)14, (GXAttrType)1);
    if (hasAlpha) {
        GXLoadTexObj((const GXTexObj*)&video->tex[video->info.cur].a, (GXTexMapID)5);
    }
    GXSetNumChans((u8)1);
    GXSetNumTexGens((u8)4);
    GXSetNumTevStages((u8)4);
    GXSetNumIndStages((u8)3);
    GXSetIndTexOrder((GXIndTexStageID)0, (GXTexCoordID)1, (GXTexMapID)1);
    GXSetIndTexOrder((GXIndTexStageID)1, (GXTexCoordID)2, (GXTexMapID)2);
    if (hasAlpha) {
        GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)0);
    } else if ((u8)a != 0xFF) {
        GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)0);
    } else {
        GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)1, (GXBlendFactor)0, (GXLogicOp)0);
    }
    GXSetTevIndirect((GXTevStageID)0, (GXIndTexStageID)1, (GXIndTexFormat)0, (GXIndTexBiasSel)7, (GXIndTexMtxID)1, (GXIndTexWrap)0, (GXIndTexWrap)0, (GXBool)0, (GXBool)0, (GXIndTexAlphaSel)0);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)0, (GXTexMapID)4, (GXChannelID)0xFF);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)8, (GXTevColorArg)14, (GXTevColorArg)2);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)0, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)6, (GXTevAlphaArg)1);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)1, (GXTevBias)0, (GXTevScale)0, (GXBool)0, (GXTevRegID)0);
    GXSetTevKColorSel((GXTevStageID)0, (GXTevKColorSel)12);
    GXSetTevKAlphaSel((GXTevStageID)0, (GXTevKAlphaSel)0x1C);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevIndirect((GXTevStageID)1, (GXIndTexStageID)1, (GXIndTexFormat)0, (GXIndTexBiasSel)7, (GXIndTexMtxID)1, (GXIndTexWrap)0, (GXIndTexWrap)0, (GXBool)0, (GXBool)0, (GXIndTexAlphaSel)0);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)3, (GXChannelID)0xFF);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)15, (GXTevColorArg)8, (GXTevColorArg)14, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)1, (GXBool)0, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)6, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)1, (GXTevBias)0, (GXTevScale)0, (GXBool)0, (GXTevRegID)0);
    GXSetTevKColorSel((GXTevStageID)1, (GXTevKColorSel)13);
    GXSetTevKAlphaSel((GXTevStageID)1, (GXTevKAlphaSel)0x1D);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevIndirect((GXTevStageID)2, (GXIndTexStageID)0, (GXIndTexFormat)0, (GXIndTexBiasSel)7, (GXIndTexMtxID)1, (GXIndTexWrap)0, (GXIndTexWrap)0, (GXBool)0, (GXBool)0, (GXIndTexAlphaSel)0);
    GXSetTevOrder((GXTevStageID)2, (GXTexCoordID)3, (GXTexMapID)0, (GXChannelID)0xFF);
    GXSetTevColorIn((GXTevStageID)2, (GXTevColorArg)15, (GXTevColorArg)8, (GXTevColorArg)12, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)2, (GXTevAlphaArg)4, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevSwapMode((GXTevStageID)2, (GXTevSwapSel)0, (GXTevSwapSel)0);
    if (hasAlpha) {
        GXSetTevIndirect((GXTevStageID)3, (GXIndTexStageID)0, (GXIndTexFormat)0, (GXIndTexBiasSel)7, (GXIndTexMtxID)1, (GXIndTexWrap)0, (GXIndTexWrap)0, (GXBool)0, (GXBool)0, (GXIndTexAlphaSel)0);
        GXSetTevOrder((GXTevStageID)3, (GXTexCoordID)3, (GXTexMapID)5, (GXChannelID)4);
        GXSetTevColorIn((GXTevStageID)3, (GXTevColorArg)1, (GXTevColorArg)0, (GXTevColorArg)14, (GXTevColorArg)15);
        GXSetTevColorOp((GXTevStageID)3, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
        GXSetTevAlphaIn((GXTevStageID)3, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)5, (GXTevAlphaArg)7);
        GXSetTevAlphaOp((GXTevStageID)3, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
        GXSetTevSwapMode((GXTevStageID)3, (GXTevSwapSel)0, (GXTevSwapSel)0);
        GXSetTevKColorSel((GXTevStageID)3, (GXTevKColorSel)14);
    } else {
        GXSetTevOrder((GXTevStageID)3, (GXTexCoordID)0xFF, (GXTexMapID)0xFF, (GXChannelID)4);
        GXSetTevColorIn((GXTevStageID)3, (GXTevColorArg)1, (GXTevColorArg)0, (GXTevColorArg)14, (GXTevColorArg)15);
        GXSetTevColorOp((GXTevStageID)3, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
        GXSetTevAlphaIn((GXTevStageID)3, (GXTevAlphaArg)7, (GXTevAlphaArg)6, (GXTevAlphaArg)5, (GXTevAlphaArg)7);
        GXSetTevAlphaOp((GXTevStageID)3, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
        GXSetTevSwapMode((GXTevStageID)3, (GXTevSwapSel)0, (GXTevSwapSel)0);
        GXSetTevKColorSel((GXTevStageID)3, (GXTevKColorSel)14);
    }
    GXColorS10 c0 = {-90, 0, -114, 135};
    GXSetTevColorS10((GXTevRegID)1, (GXColorS10)c0);
    GXColor k0 = {0, 0, 0xE2, 0x58};
    GXSetTevKColor((GXTevKColorID)0, (GXColor)k0);
    GXColor k1 = {0xB3, 0, 0, 0xB6};
    GXSetTevKColor((GXTevKColorID)1, (GXColor)k1);
    GXColor k2 = {0xFF, 0, 0xFF, 0x80};
    GXSetTevKColor((GXTevKColorID)2, (GXColor)k2);
    GXSetTevSwapModeTable((GXTevSwapSel)0, (GXTevColorChan)0, (GXTevColorChan)1, (GXTevColorChan)2, (GXTevColorChan)3);
    GXSetIndTexMtx((GXIndTexMtxID)1, gVideoIndTexMtx, (s8)4);
    f32 ys = (f32)(video->info.width >> 3) / (f32)video->rampW[0];
    f32 yt = (f32)video->info.height / (f32)video->rampW[1];
    f32 cs = (f32)(video->info.cwidth >> 3) / (f32)video->rampW2[0];
    f32 ct = (f32)video->info.cheight / (f32)video->rampW2[1];
    gVideoLumaTexMtx[0][0] = ys;
    gVideoLumaTexMtx[1][1] = yt;
    gVideoChromaTexMtx[0][0] = cs;
    gVideoChromaTexMtx[1][1] = ct;
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)4, (u32)0x1E, (GXBool)0, (u32)0x7D);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)4, (u32)0x21, (GXBool)0, (u32)0x7D);
    GXSetTexCoordGen2((GXTexCoordID)2, (GXTexGenType)1, (GXTexGenSrc)4, (u32)0x24, (GXBool)0, (u32)0x7D);
    GXSetTexCoordGen2((GXTexCoordID)3, (GXTexGenType)1, (GXTexGenSrc)5, (u32)0x27, (GXBool)0, (u32)0x7D);
    GXLoadTexMtxImm((const f32 (*)[4])(gVideoIdentityTexMtx), (u32)0x1E, (GXMtxType)1);
    GXLoadTexMtxImm((const f32 (*)[4])(gVideoLumaTexMtx), (u32)0x21, (GXMtxType)1);
    GXLoadTexMtxImm((const f32 (*)[4])(gVideoChromaTexMtx), (u32)0x24, (GXMtxType)1);
    GXLoadTexMtxImm((const f32 (*)[4])(gVideoIdentityTexMtx), (u32)0x27, (GXMtxType)1);
    GXBegin((GXPrimitive)0x80, (GXVtxFmt)0, (u16)4);
    int x1;
    int x0;
    int y0;
    x0 = (int)x;
    y0 = (int)y;
    x1 = x0 + (int)((f32)w * sx);
    s16 y1 = y0 + (int)((f32)h * sy);
    GXPosition3s16(x0, y0, 0);
    GXColor4u8(a, a, a, a);
    GXTexCoord2f32(0.0f, 0.0f);
    GXTexCoord2f32(0.0f, 0.0f);
    GXPosition3s16(x1, y0, 0);
    GXColor4u8(a, a, a, a);
    GXTexCoord2f32(1.0f, 0.0f);
    GXTexCoord2f32(1.0f, 0.0f);
    GXPosition3s16(x1, y1, 0);
    GXColor4u8(a, a, a, a);
    GXTexCoord2f32(1.0f, 1.0f);
    GXTexCoord2f32(1.0f, 1.0f);
    GXPosition3s16(x0, y1, 0);
    GXColor4u8(a, a, a, a);
    GXTexCoord2f32(0.0f, 1.0f);
    GXTexCoord2f32(0.0f, 1.0f);
}

void FlushVideoLumaPlane(Video* video) { DCStoreRange((const void*)(video->info.frames[video->info.cur].y.buf), (u32)video->frameSize); }

void ClearNextVideoBusy(Video* video) {
    int next = video->info.cur + 1;
    if (next >= video->info.count) {
        next = 0;
    }
    if (video->busy[next]) {
        video->busy[next] = 0;
    }
}

// Only its strings survive in the game.
void KernelErrorHandler(u16 err) {
    DebugPrint("error_handler(%x)", err);
}

void stack_check(void) {
    u32 here;
#ifdef __MWERKS__
    gStackCheckState.size = 0x7400;
#else
    gStackCheckState.size = 0x40000;  // PORT: host (x86) frames are larger than the Wii's; give the overrun check 256K
#endif
    gStackCheckState.top = &here;
    DebugPrint("stack_check: hoping stack size %dK from 0x%p", gStackCheckState.size / 1024, &here);
    int n = gStackCheckState.size / 4;
    for (int i = 0; i < n; i++) {
        gStackCheckState.top[-i] = 0x53FFEEDD;
    }
    gStackCheckState.bottom = &gStackCheckState.top[-(n - 1)];
}

void LogStackUsage(void) {
    u32* top = gStackCheckState.top;
    int size = gStackCheckState.size;
    for (int i = size / 4 - 1; i >= 0; i--) {
        if (top[-i] != 0x53FFEEDD) {
            DebugPrint("stack usage: %d/%dK\n", (i * 4) / 1024, size / 1024);
            return;
        }
    }
}

void CheckStackOverrun(void) {
    if (gStackCheckState.bottom && *gStackCheckState.bottom != 0x53FFEEDD) {
        GamePanic("STACK OVERRUN!");
    }
}

void fn_802E2A54(void) {}

void fn_802E2A58(void) {}

void CallHooksBegin(void);
void FileInit(void);
void InitScratchBuffer(void);
int InitializeMemorySystem(u32 size);
void InitializeSystemConfig(void);
void InitStreamFile(void);
void KeyboardInit(void);
void BgBegin(void);
void InitializeMemoryCard(void);
int InitializeProfileData(void);
void JoyInit(void);
void SpuBegin(void);
void InitStreamBanks(void);
void InitializeMp3Audio(void);
void InitializeGraphicsSystem(void);
void InitializeHomeButtonMenu(void);
void GetCurrentDate(KDate* date);
void CleanupHomeButtonResources(void);
void CleanupGraphicsAndDisplay(void);
void Mp3Shutdown(void);
void FreeStreamBankManager(void);
void SpuShutdown(void);
void JoyShutdown(void);
void PrintProfileTraceList(void);
void EndMemoryCardOperation(void);
void CheckForUnfreedHooks(void);
void ResetKeyboardChannel(void);
void StrmEnd(void);
void SystemConfigEnd(void);
void ShutdownMemorySystems(void);
void ScratchEnd(void);
void FileShutdown(void);
void CallHooksEnd(void);

int KernelInit(void) {
    OSInit();
    VIInit();
    LCEnable();
    CallHooksBegin();
    FileInit();
    InitScratchBuffer();
    LogBuildInfo();
    fn_802E2A54();
    InitializeMemorySystem(0x2000000);
    InitializeSystemConfig();
    InitStreamFile();
    KeyboardInit();
    BgBegin();
    InitializeMemoryCard();
    InitializeProfileData();
    JoyInit();
    SpuBegin();
    InitStreamBanks();
    InitializeMp3Audio();
    InitializeGraphicsSystem();
    InitializeHomeButtonMenu();
    KDate d;
    GetCurrentDate(&d);
    DebugPrint("date: %d/%d/%d (%d)", d.month, d.day, d.year, d.wday);
    DebugPrint("time: %d:%02d:%02d", d.hour, d.min, d.sec);
    stack_check();
    RegisterBackgroundTask(CheckStackOverrun, "check_stack");
    return 1;
}

void ShutdownSystems(void) {
    RemoveBackgroundFunction(CheckStackOverrun);
    LogStackUsage();
    CleanupHomeButtonResources();
    CleanupGraphicsAndDisplay();
    Mp3Shutdown();
    FreeStreamBankManager();
    SpuShutdown();
    JoyShutdown();
    PrintProfileTraceList();
    EndMemoryCardOperation();
    CheckForUnfreedHooks();
    ResetKeyboardChannel();
    StrmEnd();
    SystemConfigEnd();
    ShutdownMemorySystems();
    fn_802E2A58();
    CloseLogFile();
    ScratchEnd();
    FileShutdown();
    CallHooksEnd();
}

int main(void) {
    char cmd[0x100] = {0};
    if (ParseCommandLine(cmd) && KernelInit()) {
        AppMain();
        ShutdownSystems();
    }
    OSPanic("kernel.cpp", 210, "END");
    return 0;
}

#define OS_BUS_CLOCK (*(u32*)0x800000F8)

s32 GetMilliseconds(void) {
    s64 t = OSGetTime();
    if (!gStartTime) {
        gStartTime = t;
    }
    return (t - gStartTime) / ((OS_BUS_CLOCK / 4) / 1000);
}

s64 GetMicroseconds(void) {
    s64 t = OSGetTime();
    return ((t - gStartTime) * 8) / ((OS_BUS_CLOCK / 4) / 125000);
}

void GetCurrentDate(KDate* date) {
    KCalendar calendar;
    OSTicksToCalendarTime((s64)(OSGetTime()), (OSCalendarTime*)&calendar);
    date->sec = calendar.sec;
    date->min = calendar.min;
    date->hour = calendar.hour;
    date->day = calendar.mday;
    date->month = calendar.mon + 1;
    date->year = calendar.year;
    date->wday = calendar.wday;
    date->msec = calendar.msec;
}

void BusyWaitMilliseconds(int ms) {
    s64 wait = (s64)ms * 1000;
    s64 start = GetMicroseconds();
    s64 now;
    do {
        now = GetMicroseconds();
    } while (now - start < wait && now >= start);
}

void RegisterResetCallback(int (*cb)(int, int), const char* name) {
    int i = gResetCallbackCount++;
    gResetCallbacks[i] = cb;
    gResetCallbackNames[i] = name;
}

void ResetSystem(int mode) {
    DebugPrint("resetting system...");
    for (int i = 0; i < gResetCallbackCount; i++) {
        if (gResetCallbacks[i](0, mode) == 1) {
            DebugPrint(" reset cancelled by %s", gResetCallbackNames[i]);
            return;
        }
    }
    DebugPrint("kernel: reset is okay");
    for (int i = gResetCallbackCount - 1; i >= 0; i--) {
        gResetCallbacks[i](1, mode);
    }
    DebugPrint("kernel: cancelling DVD...");
    if (DVDCancelAll()) {
        DebugPrint("DVDCancelAll fails");
    }
    DebugPrint("doing reset %d", mode);
    if (mode == 0) {
        if (!IsDiscErrorActive() || IsResetRequested()) {
            DebugPrint("kernel: doing restart");
            OSRestart((u32)0);
        } else {
            DebugPrint("kernel: restart during disk error (go to menu)");
            OSReturnToMenu();
        }
    } else if (mode == 2) {
        DebugPrint("kernel: doing power down");
        __WPADShutdown();
        DebugPrint("kernel: waiting for WPAD to shut down");
        while (WPADGetStatus() == 4) {
        }
        DebugPrint("kernel: WPAD has shut down");
        OSShutdownSystem();
    } else {
        DebugPrint("kernel: doing return to menu");
        OSReturnToMenu();
    }
}

void PlatExitProcess(int code) { GamePanic("PlatExitProcess(%d)", code); }

}  // extern "C"

// The indirect-texture matrix, then the texture matrix (retail aligns it to 16).
namespace {
const f32 gVideoIndTexMtx[2][3] = {{0.5f, 0.0f, 0.0f}, {0.0f, 0.0625f, 0.0f}};
const f32 gVideoIdentityTexMtx[2][4] __attribute__((aligned(16))) =
    {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}};
}
