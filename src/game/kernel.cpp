// Wii startup, clocks and system reset. This file also prepares and draws Bink movie frames.
// 1. main passes an empty command line. Start the OS and video interface, files and memory, then
//    streaming, the keyboard, background tasks, saves, profiling, controllers, sound, graphics and HOME.
//    AppMain runs the game. The normal front end loops, so it never returns here for shutdown.
// 2. A background task checks the last word of a 29 KiB stack area filled at startup. A change
//    stops the game. The first millisecond reading sets the time origin used by both clocks.
// 3. A system reset takes a separate path. Ask callbacks in registration order. A callback could
//    cancel the reset, but the installed ones all agree. Call them in reverse order for cleanup,
//    including a wait for pending saves, then ask the disc drive to cancel its work.
//    A restart during a disc error goes to the Wii Menu, unless the "error" is just a released Reset button.
//    The other requests return to the Wii Menu or shut down the controllers and power off.
// For movies, two lookup textures let GX read linear rows as tiles. Four texture stages combine the
// brightness and color planes into a screen rectangle.
// Unused: a separate plane would control transparency, but none of the three US movies has one.
// Talks to: app, file, mem, bg, rmemcard, rjoy, spu, sdmp3, gx, homebtn, discerr and tevbink.
#include "game/prof.h"
#include "game/sdmp3.h"
#include "game/bg.h"
#include "game/mem.h"
#include "game/homebtn.h"
#include "game/common.h"
#include "game/ptrint.h"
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
#include "game/spu.h"
#include "game/gx.h"
#include "game/keybd.h"
#include "game/joy.h"
#include "game/file.h"
#include "game/rmemcard.h"
#include "game/strmbank.h"
#include "game/strmfile.h"
#include "game/sysconfig.h"
#include "game/scratch.h"
#include "game/app.h"
#include "game/callhook.h"

extern "C" {
void* radmalloc(s32 bytes);
void radfree(void* allocation);
int DVDCancelAll(void);
void __WPADShutdown(void);
s32 WPADGetStatus(void);

}

struct KStack {
    // Bytes stack_check fills with 0x53FFEEDD: 0x7400 on the Wii.
    s32 size;     // offset 0x0
    // A local of stack_check; the fill runs down from it.
    u32* top;     // offset 0x4
    // Lowest filled word; CheckStackOverrun panics once it changes.
    u32* bottom;  // offset 0x8
};

struct KError {
    // gKernelErrors, the one entry {2, "DSI", 0}, is never read.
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

// Calls radfree on video->mem if present and clears that pointer.
void FreeVideoMemory(Video* video) {
    if (video->mem) {
        radfree(video->mem);
        video->mem = 0;
    }
}

// The smallest power of two above x (an exact power of two gives the next one up).
u32 NextPowerOfTwo(u32 x) { return 1 << (32 - __cntlzw(x)); }

// An indirect offset table: texel (k, row) holds i / 4 - k and i % 4 - row, each plus 128, where
// i = row * (w >> 3) + k; only the first w >> 3 texels of a row are written. Through DrawVideoFrame's indirect
// matrix the first is a step of 8 texels and the second a step of one row: together they send each 8-byte
// group of a linear Bink row to where GX's 8x4 tiles keep it.
void FillVideoOffsetRows(u8* dst, u32 w, u32 pitch) {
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

// Swizzles linear rows into tiles of 4 rows by 8 bytes (0x20 bytes per tile), stepping through the source row by row.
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

// Sets the same wrap mode on both axes, nearest filtering and no mipmaps for a video texture. Always returns 1.
int InitVideoTexObj(u32 w, u32 h, int fmt, int wrap, GXTexObj* obj, void* image) {
    GXInitTexObj(obj, image, (u16)w, (u16)h, (GXTexFmt)fmt, (GXTexWrapMode)wrap, (GXTexWrapMode)wrap, GX_FALSE);
    GXInitTexObjLOD(obj, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    return 1;
}

// Rounds video plane and offset texture byte counts up to a multiple of 128 with unsigned arithmetic.
u32 AlignUpTo128(u32 n) { return (n + 0x7F) & ~0x7F; }

// The offset texture width for width w: w >> 3 rounded up to a multiple of 4, then up to a power of two.
u32 GetVideoTileCount(u32 w) {
    u32 n = ((w >> 3) + 3) & ~3;
    if (n & (n - 1)) {
        return NextPowerOfTwo(n);
    }
    return n;
}

// Builds one 4-row offset texture in buf and returns its size in bytes, rounded up to 128.
u32 BuildVideoOffsetTexture(u8* buf, GXTexObj* obj, u32* outW, u32* outH, u32 w) {
    u8 tmp[0x800];
    u32 n = GetVideoTileCount(w);
    *outW = n;
    *outH = 4;
    u32 size = AlignUpTo128(n << 3);
    FillVideoOffsetRows(tmp, w, n);
    SwizzleRowsToTiles(buf, tmp, n, 4, 2);
    DCFlushRange(buf, size);
    InitVideoTexObj(n, 4, GX_TF_IA8, GX_REPEAT, obj, buf);
    return size;
}

// Builds the luma offset texture at buf and the chroma offset texture immediately after the aligned luma data.
void BuildVideoOffsetTextures(Video* video, u8* buf) {
    u32 size = BuildVideoOffsetTexture(buf, &video->lumaOffsetTex, &video->lumaOffsetTexSize[0],
                                       &video->lumaOffsetTexSize[1], video->info.width);
    BuildVideoOffsetTexture(buf + size, &video->chromaOffsetTex, &video->chromaOffsetTexSize[0],
                            &video->chromaOffsetTexSize[1], video->info.cWidth);
}

// Lays out one frame's planes (luma, alpha, then the two chroma planes, each rounded up to 128 bytes; a plane
// that is not wanted takes none) and the size of the two offset textures. Outputs the plane offsets, the size
// of one frame and the plane pitches.
void CalculateVideoBufferOffsets(BinkFrameBuffers8011* i, u32* offCr, u32* offCb, u32* offA, u32* frame, u32* ramps,
                                 u32* lumaW, u32* chromaW) {
    u32 wy;
    if (i->frames[0].y.wanted) {
        wy = i->width;
    } else {
        wy = 0;
    }
    u32 wa;
    if (i->frames[0].a.wanted) {
        wa = i->width;
    } else {
        wa = 0;
    }
    u32 wc;
    if (i->frames[0].cr.wanted) {
        wc = i->cWidth;
    } else {
        wc = 0;
    }
    u32 h = i->height;
    u32 ch = i->cHeight;
    u32 sy = AlignUpTo128(wy * h);
    u32 sa = AlignUpTo128(wa * h);
    u32 sc = AlignUpTo128(wc * ch);
    *ramps = AlignUpTo128(GetVideoTileCount(i->width) << 3) + AlignUpTo128(GetVideoTileCount(i->cWidth) << 3);
    u32 ya = sy + sa;
    *offA = sy;
    *offCr = ya;
    *offCb = sc + ya;
    *frame = ya + sc * 2;
    *lumaW = wy | wa;
    *chromaW = wc;
}

// Allocates one block for the offset textures and every frame's planes, points each wanted plane at its place and
// makes its texture object. Returns 0 (and frees the block) only if the allocation fails; otherwise 1.
int AllocateVideoFrames(Video* video) {
    u32 offCr, offCb, offA, frame, ramps, lumaW, chromaW;
    CalculateVideoBufferOffsets(&video->info, &offCr, &offCb, &offA, &frame, &ramps, &lumaW, &chromaW);
    void* mem = radmalloc(ramps + frame * video->info.count + 0x7F);
    if (mem) {
        video->mem = mem;
        u8* p = (u8*)(((UPtrInt)mem + 0x7F) & ~0x7F);  // the first 128-byte boundary in the block
        for (int k = 0; k < video->info.count; k++) {
            if (video->info.frames[k].y.wanted) {
                video->info.frames[k].y.buffer = p;
                video->info.frames[k].y.pitch = lumaW;
                if (!InitVideoTexObj(lumaW, video->info.height, GX_TF_I8, GX_CLAMP, &video->tex[k].y, p)) {
                    goto fail;
                }
            }
            if (video->info.frames[k].cr.wanted) {
                video->info.frames[k].cr.buffer = p + offCr;
                video->info.frames[k].cr.pitch = chromaW;
                if (!InitVideoTexObj(chromaW, video->info.cHeight, GX_TF_I8, GX_CLAMP, &video->tex[k].cr, p + offCr)) {
                    goto fail;
                }
            }
            if (video->info.frames[k].cb.wanted) {
                video->info.frames[k].cb.buffer = p + offCb;
                video->info.frames[k].cb.pitch = chromaW;
                if (!InitVideoTexObj(chromaW, video->info.cHeight, GX_TF_I8, GX_CLAMP, &video->tex[k].cb, p + offCb)) {
                    goto fail;
                }
            }
            if (video->info.frames[k].a.wanted) {
                video->info.frames[k].a.buffer = p + offA;
                video->info.frames[k].a.pitch = lumaW;
                if (!InitVideoTexObj(lumaW, video->info.height, GX_TF_I8, GX_CLAMP, &video->tex[k].a, p + offA)) {
                    goto fail;
                }
            }
            p += frame;
        }
        video->frameSize = frame;
        BuildVideoOffsetTextures(video, p);
        return 1;
    }
fail:  // no memory, or a plane's texture object could not be made
    FreeVideoMemory(video);
    return 0;
}

// Draw the current movie frame as a rectangle. Truncate the origin and scaled dimensions to integers.
// RenderBinkMovie supplies full opacity. With an alpha plane, the last of four texture stages combines
// that plane with the vertex alpha and blends the result. Without it, the opaque draw replaces the pixel.
// Unused: a caller could fade the rectangle. Alpha up to 0.01 gives zero, from 0.99 gives 255, and
// values between are multiplied by 255 and rounded.
void DrawVideoFrame(Video* video, u32 w, u32 h, f32 x, f32 y, f32 sx, f32 sy, f32 alpha) {
    int hasAlpha;
    int a;
    if (alpha >= 0.99f) {
        a = 0xFF;
    } else if (alpha <= 0.01f) {
        a = 0;
    } else {
        // Alpha as a byte, rounded.
        f32 scaled = 0.5f + 255.0f * alpha;
        a = (int)scaled;
    }
    GXTexMapID alphaMap;
    if (video->info.frames[0].a.buffer) {
        hasAlpha = 1;
        alphaMap = GX_TEXMAP5;
    } else {
        hasAlpha = 0;
    }
    video->busy[video->info.current_frame] = 1;
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_S16, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
    GXClearVtxDesc();
    GXLoadTexObj(&video->tex[video->info.current_frame].y, GX_TEXMAP0);
    GXLoadTexObj(&video->lumaOffsetTex, GX_TEXMAP1);
    GXLoadTexObj(&video->chromaOffsetTex, GX_TEXMAP2);
    GXLoadTexObj(&video->tex[video->info.current_frame].cr, GX_TEXMAP3);
    GXLoadTexObj(&video->tex[video->info.current_frame].cb, GX_TEXMAP4);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX1, GX_DIRECT);
    if (hasAlpha) {
        GXLoadTexObj(&video->tex[video->info.current_frame].a, alphaMap);
    }
    GXSetNumChans(1);
    GXSetNumTexGens(4);
    GXSetNumTevStages(4);
    GXSetNumIndStages(3);
    GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD1, GX_TEXMAP1);
    GXSetIndTexOrder(GX_INDTEXSTAGE1, GX_TEXCOORD2, GX_TEXMAP2);
    if (hasAlpha) {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    } else if ((u8)a != 0xFF) {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    } else {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    }
    // TEV stages 0 and 1 combine Cb and Cr before stage 2 adds luma
    GXSetTevIndirect(GX_TEVSTAGE0, GX_INDTEXSTAGE1, GX_ITF_8, GX_ITB_STU, GX_ITM_0, GX_ITW_OFF, GX_ITW_OFF, GX_FALSE,
                     GX_FALSE, GX_ITBA_OFF);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP4, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_C0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_A0);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_SUB, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K0_A);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevIndirect(GX_TEVSTAGE1, GX_INDTEXSTAGE1, GX_ITF_8, GX_ITB_STU, GX_ITM_0, GX_ITW_OFF, GX_ITW_OFF, GX_FALSE,
                     GX_FALSE, GX_ITBA_OFF);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP3, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_SUB, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K1);
    GXSetTevKAlphaSel(GX_TEVSTAGE1, GX_TEV_KASEL_K1_A);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevIndirect(GX_TEVSTAGE2, GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_STU, GX_ITM_0, GX_ITW_OFF, GX_ITW_OFF, GX_FALSE,
                     GX_FALSE, GX_ITBA_OFF);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD3, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_TEXC, GX_CC_ONE, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_TEXA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    if (hasAlpha) {
        GXSetTevIndirect(GX_TEVSTAGE3, GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_STU, GX_ITM_0, GX_ITW_OFF, GX_ITW_OFF,
                         GX_FALSE, GX_FALSE, GX_ITBA_OFF);
        GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD3, alphaMap, GX_COLOR0A0);
        GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_APREV, GX_CC_CPREV, GX_CC_KONST, GX_CC_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn(GX_TEVSTAGE3, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
        GXSetTevAlphaOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevKColorSel(GX_TEVSTAGE3, GX_TEV_KCSEL_K2);
    } else {
        GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
        GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_APREV, GX_CC_CPREV, GX_CC_KONST, GX_CC_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn(GX_TEVSTAGE3, GX_CA_ZERO, GX_CA_KONST, GX_CA_RASA, GX_CA_ZERO);
        GXSetTevAlphaOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevKColorSel(GX_TEVSTAGE3, GX_TEV_KCSEL_K2);
    }
    GXColorS10 c0 = {-90, 0, -114, 135};
    GXSetTevColorS10(GX_TEVREG0, c0);
    GXColor k0 = {0, 0, 0xE2, 0x58};
    GXSetTevKColor(GX_KCOLOR0, k0);
    GXColor k1 = {0xB3, 0, 0, 0xB6};
    GXSetTevKColor(GX_KCOLOR1, k1);
    GXColor k2 = {0xFF, 0, 0xFF, 0x80};
    GXSetTevKColor(GX_KCOLOR2, k2);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetIndTexMtx(GX_ITM_0, gVideoIndTexMtx, 4);
    // Scale the offset lookups in eight-pixel columns and single rows for luma and chroma
    f32 ys = (f32)(video->info.width >> 3) / (f32)video->lumaOffsetTexSize[0];
    f32 yt = (f32)video->info.height / (f32)video->lumaOffsetTexSize[1];
    f32 cs = (f32)(video->info.cWidth >> 3) / (f32)video->chromaOffsetTexSize[0];
    f32 ct = (f32)video->info.cHeight / (f32)video->chromaOffsetTexSize[1];
    gVideoLumaTexMtx[0][0] = ys;
    gVideoLumaTexMtx[1][1] = yt;
    gVideoChromaTexMtx[0][0] = cs;
    gVideoChromaTexMtx[1][1] = ct;
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX1, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX2, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD3, GX_TG_MTX2x4, GX_TG_TEX1, GX_TEXMTX3, GX_FALSE, GX_PTIDENTITY);
    GXLoadTexMtxImm(gVideoIdentityTexMtx, GX_TEXMTX0, GX_MTX_2x4);
    GXLoadTexMtxImm(gVideoLumaTexMtx, GX_TEXMTX1, GX_MTX_2x4);
    GXLoadTexMtxImm(gVideoChromaTexMtx, GX_TEXMTX2, GX_MTX_2x4);
    GXLoadTexMtxImm(gVideoIdentityTexMtx, GX_TEXMTX3, GX_MTX_2x4);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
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

// Stores the current frame's planes (all of them, from the luma plane on) from the CPU cache to memory.
void StoreVideoFrame(Video* video) {
    DCStoreRange(video->info.frames[video->info.current_frame].y.buffer, video->frameSize);
}

// Clears the busy mark of the frame after the current one (wrapping to 0). Nothing waits on the busy marks:
// DrawVideoFrame sets them and only this clears them.
void ClearNextVideoBusy(Video* video) {
    int next = video->info.current_frame + 1;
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

// Fills the stack below this call with 0x53FFEEDD, 0x7400 bytes on the Wii, and remembers the last word.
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

// Unused on the normal menu path. The shutdown scan finds the deepest changed word and discards the result.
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

// Panics if the last word of the filled area has been overwritten.
void CheckStackOverrun(void) {
    if (gStackCheckState.bottom && *gStackCheckState.bottom != 0x53FFEEDD) {
        GamePanic("STACK OVERRUN!");
    }
}

// Empty startup hook between build logging and memory system initialization.
void OnKernelInit(void) {}

// Empty hook after memory teardown if AppMain returns. The normal front end stays in its menu loop.
void OnKernelShutdown(void) {}


// Start the Wii services and game systems, read the date and set up the stack guard.
int KernelInit(void) {
    OSInit();
    VIInit();
    LCEnable();
    CallHooksBegin();
    FileInit();
    InitScratchBuffer();
    LogBuildInfo();
    OnKernelInit();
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

// Unused on the normal menu path. If AppMain returned, this would tear down the game systems.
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
    OnKernelShutdown();
    CloseLogFile();
    ScratchEnd();
    FileShutdown();
    CallHooksEnd();
}

// Start with no command-line switches. If the game returns, shut down. Reaching the end is fatal.
int main(void) {
    char cmd[0x100] = {0};
    if (ParseCommandLine(cmd) && KernelInit()) {
        AppMain();
        ShutdownSystems();
    }
    OSPanic("kernel.cpp", 210, "END");
    return 0;
}

// Milliseconds since the first call.
s32 GetMilliseconds(void) {
    s64 t = OSGetTime();
    if (!gStartTime) {
        gStartTime = t;
    }
    return OS_TICKS_TO_MSEC(t - gStartTime);
}

// Microseconds since the first GetMilliseconds call.
s64 GetMicroseconds(void) {
    s64 t = OSGetTime();
    return OS_TICKS_TO_USEC(t - gStartTime);
}

// Fills date with the current calendar time from the OS clock, month counted from 1 (KernelInit, PlayAttractMovie).
void GetCurrentDate(KDate* date) {
    OSCalendarTime calendar;
    OSTicksToCalendarTime(OSGetTime(), &calendar);
    date->sec = calendar.sec;
    date->min = calendar.min;
    date->hour = calendar.hour;
    date->day = calendar.mday;
    date->month = calendar.month + 1;
    date->year = calendar.year;
    date->wday = calendar.wday;
    date->msec = calendar.msec;
}

// Spins on the microsecond clock for ms milliseconds.
void BusyWaitMilliseconds(int ms) {
    s64 wait = (s64)ms * 1000;
    s64 start = GetMicroseconds();
    s64 now;
    do {
        now = GetMicroseconds();
    } while (now - start < wait && now >= start);
}

// Adds a reset callback (at most 16, not checked). It is called with 0 to ask (return 1
// vetoes) and then with 1 to carry out.
void RegisterResetCallback(int (*cb)(int, int), const char* name) {
    int i = gResetCallbackCount++;
    gResetCallbacks[i] = cb;
    gResetCallbackNames[i] = name;
}

// Ask each registered system for permission in registration order. The display, Wii Remotes, save data,
// MP3 player, sound system and disc audio all allow the reset. Run cleanup in reverse order and ask the
// disc drive to cancel its work. A restart returns to the Wii Menu if the game has recorded a disc error.
// If the game recorded a Reset button release or no error, restart normally. A direct Wii Menu request
// always goes there. Power off waits for the Wii Remotes to shut down.
// Unused: a refusal would stop the reset before cleanup.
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
            OSRestart(0);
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

// Panics with the exit code after the callbacks run. A resource set load failure supplies code 2.
void PlatExitProcess(int code) { GamePanic("PlatExitProcess(%d)", code); }

// The indirect-texture matrix, then the texture matrix (16-byte aligned).
namespace {
const f32 gVideoIndTexMtx[2][3] = {{0.5f, 0.0f, 0.0f}, {0.0f, 0.0625f, 0.0f}};
const f32 gVideoIdentityTexMtx[2][4] ALIGN(16) =
    {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}};
}
