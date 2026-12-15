// gx canvases (0x802C2CAC-0x802C5130): software pixel buffers in 16-bit (1 = ARGB4444, 3 = RGB555,
// 4 = RGB565) or 32-bit (5 = ARGB8888) formats, with a clip rect, a current-canvas pointer for point/
// rect/line drawing, format-converting copies and alpha blits between canvases, "CANV" resources, and
// RLE-encoded "STMP" stamps drawn through a 256-entry palette. Colours are passed as a pair of 16-bit
// values (565 in the high half, 555 in the low half). Names are guesses apart from the strings.
// Talks to: res.
#include <stdlib.h>
#include <string.h>
#include "game/common.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/gxcanvas.h"
#include "game/byteswap.h"

extern "C" {
void* ResourceGet(const char* name, u32 tag, u32* version, u32* size, int flags, u8* swapped);
int ReleaseResource(void* res);
void BlitCanvasToDisplay(void* src, int x, int y);
}


// An RLE stamp: per frame and row, a byte stream of runs (bit 7 set = opaque run of palette indices).
struct gxStamp {
    s32 w;            // offset 0x0
    s32 h;            // offset 0x4
    s32 ox;           // offset 0x8
    s32 oy;           // offset 0xC
    s32 frames;       // offset 0x10
    u16 pal555[256];  // offset 0x14
    u16 pal565[256];  // offset 0x214
    u32 pal8888[256]; // offset 0x414
    u8** rows;        // offset 0x814
    u8* runs;         // offset 0x818
};

static inline s8 gxFmt(const gxCanvas* c) { return c->fmt; }
static inline int gxIs16(s8 fmt) { return fmt != 5 && fmt != 6; }
static inline int gxBpp(s8 fmt) { return fmt == 5 ? 4 : 2; }

static inline u16 gxPack555(int r, int g, int b) { return ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3); }
static inline u16 gxPack565(int r, int g, int b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3); }
static inline u32 gxColor(u32 r, u32 g, u32 b) { return (gxPack565(r, g, b) << 16) | gxPack555(r, g, b); }
extern const u32 gColorBlack = gxColor(0, 0, 0);
extern const u32 lbl_8055FBC4 = gxColor(0, 0, 0xFF);
extern const u32 gColorDarkGreen = gxColor(0, 0x7F, 0);
extern const u32 gColorDarkCyan = gxColor(0, 0x7F, 0x7F);
extern const u32 gColorDarkRed = gxColor(0x7F, 0, 0);
extern const u32 gColorDarkMagenta = gxColor(0x7F, 0, 0x7F);
extern const u32 gColorDarkYellow = gxColor(0x7F, 0x7F, 0);
extern const u32 gColorGray = gxColor(0x7F, 0x7F, 0x7F);
extern const u32 gColorDarkGray = gxColor(0x40, 0x40, 0x40);
extern const u32 gColorBlue = gxColor(0, 0, 0xFF);
extern const u32 gColorGreen = gxColor(0, 0xFF, 0);
extern const u32 gColorCyan = gxColor(0, 0xFF, 0xFF);
extern const u32 gColorRed = gxColor(0xFF, 0, 0);
extern const u32 gColorMagenta = gxColor(0xFF, 0, 0xFF);
extern const u32 gColorYellow = gxColor(0xFF, 0xFF, 0);
extern const u32 gColorWhite = gxColor(0xFF, 0xFF, 0xFF);
gxCanvas* gCurrentCanvas;

// Default canvas format (vidsetup writes it). 8-aligned type: retail .sdata keeps the "canvas" literal at +8,
// after 7 zero bytes (user-approved layout 2026-12-01; the struct form itself is unproven).
struct CanvasDefault {
    s8 fmt;
} __attribute__((aligned(8)));
CanvasDefault gCanvasDefaultFormat = {3};

extern "C" {

void InitializeCanvasBuffer(gxCanvas* c, int w, int h, s8 fmt);
void ResetCanvasClip(gxCanvas* c);
void DrawDebugTextCharacter(int x, int y, int ch, u32 color);

u32 ConvertRgb5ToRgba8(u16 color) { return 0xFF000000 | ((color & 0x7C00) << 9) | ((color & 0x3E0) << 6) | ((color & 0x1F) << 3); }

u32 ConvertRgb565ToArgb8888(u16 color) { return 0xFF000000 | ((color & 0xF800) << 8) | ((color & 0x7E0) << 5) | ((color & 0x1F) << 3); }

void SetCanvasSize(gxCanvas* c, int w, int h) { InitializeCanvasBuffer(c, w, h, gCanvasDefaultFormat.fmt); }

void InitializeCanvasBuffer(gxCanvas* c, int w, int h, s8 fmt) {
    c->fmt = fmt;
    c->flags = 0x82;
    c->data = MemAlloc("canvas", w * h * gxBpp(fmt));
    c->w = w;
    c->h = h;
    c->stride = w * gxBpp(fmt);
    ResetCanvasClip(c);
}

void FreeCanvasPixels(gxCanvas* c) {
    MemFreeType1(c->data);
    memset(c, 0, sizeof(gxCanvas));
}

gxCanvas* gxCanvasGet(const char* name) {
    u32 ver;
    u32 size;
    u8 swapped;
    gxCanvas* c = (gxCanvas*)ResourceGet(name, 'CANV', &ver, &size, 0, &swapped);
    if (c) {
        if (ver == 1) {
            if (swapped) {
                SwapWord(&c->data);
                SwapWord(&c->w);
                SwapWord(&c->h);
                SwapWord(&c->stride);
                SwapWord(&c->cx0);
                SwapWord(&c->cy0);
                SwapWord(&c->cx1);
                SwapWord(&c->cy1);
                u32* pixels = (u32*)(c + 1);
                c->data = pixels;
                for (int y = 0; y < c->h; y++) {
                    for (int x = 0; x < c->w; x++) {
                        *pixels = (*pixels >> 8) | (*pixels << 24);
                        pixels++;
                    }
                }
            }
        } else {
            GamePanic("gxCanvasGet(%s): wrong ver (%x != %x)", name, ver, 1);
        }
    } else {
        GamePanic("gxCanvasGet(%s) fails", name);
    }
    return c;
}

void ReleaseCanvas(gxCanvas* c) { ReleaseResource(c); }

void SetCanvasClip(gxCanvas* c, int x0, int y0, int x1, int y1) {
    c->cx0 = x0 >= 0 ? x0 : 0;
    c->cy0 = y0 >= 0 ? y0 : 0;
    c->cx1 = x1 < c->w ? x1 : c->w;
    c->cy1 = y1 < c->h ? y1 : c->h;
}

void ResetCanvasClip(gxCanvas* c) {
    c->cx0 = 0;
    c->cy0 = 0;
    c->cx1 = c->w;
    c->cy1 = c->h;
}

gxCanvas* SetCurrentCanvas(gxCanvas* c) {
    gxCanvas* old = gCurrentCanvas;
    gCurrentCanvas = c;
    return old;
}

u16* GetPixelAddress(gxCanvas* c, int x, int y) { return (u16*)((u8*)c->data + x * 2 + c->stride * y); }

u32* GetCanvasPixel32(gxCanvas* c, int x, int y) { return (u32*)((u8*)c->data + x * 4 + c->stride * y); }

int ClipRectCoordinates(gxCanvas* c, int* x0, int* y0, int* x1, int* y1) {
    if (*x0 >= c->cx1) {
        return 0;
    }
    if (*y0 >= c->cy1) {
        return 0;
    }
    if (*x0 < c->cx0) {
        *x0 = c->cx0;
    }
    if (*y0 < c->cy0) {
        *y0 = c->cy0;
    }
    if (*x1 > c->cx1) {
        *x1 = c->cx1;
    }
    if (*y1 > c->cy1) {
        *y1 = c->cy1;
    }
    if (*x0 >= *x1) {
        return 0;
    }
    return *y0 < *y1;
}

int IsPointInCanvas(gxCanvas* c, int x, int y) {
    if (x >= c->cx0 && y >= c->cy0 && x < c->cx1 && y < c->cy1) {
        return 1;
    }
    return 0;
}

// Clips a w*h blit to (dx, dy) against the canvas clip rect, adjusting the source position to match.
int ClipBlitToCanvas(gxCanvas* c, int* dx, int* dy, int* sx, int* sy, int* w, int* h) {
    if (*dx + *w < c->cx0) {
        return 0;
    }
    if (*dy + *h < c->cy0) {
        return 0;
    }
    if (*dx >= c->cx1) {
        return 0;
    }
    if (*dy >= c->cy1) {
        return 0;
    }
    if (*dx < c->cx0) {
        int clip_delta = c->cx0 - *dx;
        *sx += clip_delta;
        *w -= clip_delta;
        *dx = c->cx0;
    }
    if (*dy < c->cy0) {
        int clip_delta = c->cy0 - *dy;
        *sy += clip_delta;
        *h -= clip_delta;
        *dy = c->cy0;
    }
    if (*dx + *w > c->cx1) {
        *w -= *dx + *w - c->cx1;
    }
    if (*dy + *h > c->cy1) {
        *h -= *dy + *h - c->cy1;
    }
    if (*w <= 0) {
        return 0;
    }
    return *h > 0;
}

void SetCanvasPixel16(int x, int y, u32 color);
void SetPixelColor(int x, int y, u32 color);

void gxPoint(int x, int y, u32 color) {
    gxCanvas* c = gCurrentCanvas;
    if (c->flags & 4) {
        return;
    }
    s8 fmt = c->fmt;
    if (gxIs16(fmt)) {
        SetCanvasPixel16(x, y, color);
    } else if (fmt == 5) {
        SetPixelColor(x, y, color);
    } else {
        GamePanic("gxPoint: bad format %d", gxFmt(c));
    }
}

void SetCanvasPixel16(int x, int y, u32 color) {
    if (IsPointInCanvas(gCurrentCanvas, x, y)) {
        u16 pixel_color = color >> 16;
        if (gCurrentCanvas->fmt == 3) {
            pixel_color = color;
        }
        *GetPixelAddress(gCurrentCanvas, x, y) = pixel_color;
    }
}

static inline u32 gx565To8888(u32 color) { return 0xFF000000 | ((color & 0xF800) << 8) | ((color & 0x7E0) << 5) | ((color & 0x1F) << 3); }

void SetPixelColor(int x, int y, u32 color) {
    if (IsPointInCanvas(gCurrentCanvas, x, y)) {
        u32* dst_pixel = GetCanvasPixel32(gCurrentCanvas, x, y);
        *dst_pixel = gx565To8888(color >> 16);
    }
}

void FillCanvasRect16(int x0, int y0, int x1, int y1, u32 color);
void FillCanvasRect32(int x0, int y0, int x1, int y1, u32 color);
void FillCanvasRect4444(int x0, int y0, int x1, int y1, u32 color);

void FillCanvasRect(int x0, int y0, int x1, int y1, u32 color) {
    gxCanvas* c = gCurrentCanvas;
    if (gxIs16(c->fmt)) {
        if (c->fmt != 1) {
            FillCanvasRect16(x0, y0, x1, y1, color);
        } else {
            FillCanvasRect4444(x0, y0, x1, y1, color);
        }
    } else if (c->fmt == 5) {
        FillCanvasRect32(x0, y0, x1, y1, color);
    }
}

void FillCanvasRect16(int x0, int y0, int x1, int y1, u32 color) {
    if (x1 == x0 || y1 == y0) {
        return;
    }
    if (!ClipRectCoordinates(gCurrentCanvas, &x0, &y0, &x1, &y1)) {
        return;
    }
    u16 pixel_color = color >> 16;
    int w = x1 - x0;
    int h = y1 - y0;
    if (gCurrentCanvas->fmt == 3) {
        pixel_color = color;
    }
    u16* dst_pixel = GetPixelAddress(gCurrentCanvas, x0, y0);
    int skip = (gCurrentCanvas->stride - w * 2) / 2;
    do {
        int n = w;
        do {
            *dst_pixel++ = pixel_color;
        } while (--n > 0);
        dst_pixel += skip;
    } while (--h > 0);
}

void FillCanvasRect32(int x0, int y0, int x1, int y1, u32 color) {
    if (x1 == x0 || y1 == y0) {
        return;
    }
    if (!ClipRectCoordinates(gCurrentCanvas, &x0, &y0, &x1, &y1)) {
        return;
    }
    u32 pixel_color;
    int w = x1 - x0;
    int h = y1 - y0;
    pixel_color = gx565To8888(color >> 16);
    u32* dst_pixel = GetCanvasPixel32(gCurrentCanvas, x0, y0);
    int skip = (gCurrentCanvas->stride - w * 4) / 4;
    do {
        int n = w;
        do {
            *dst_pixel++ = pixel_color;
        } while (--n > 0);
        dst_pixel += skip;
    } while (--h > 0);
}

// ARGB4444: replaces the colour and keeps the destination alpha.
void FillCanvasRect4444(int x0, int y0, int x1, int y1, u32 color) {
    if (x1 == x0 || y1 == y0) {
        return;
    }
    if (!ClipRectCoordinates(gCurrentCanvas, &x0, &y0, &x1, &y1)) {
        return;
    }
    u16 pixel_color;
    int w = x1 - x0;
    int h = y1 - y0;
    int b = (color & 0x1F) << 3;
    pixel_color = (b >> 4) | (((color >> 2) & 0xF0) | ((color >> 3) & 0xF00));
    u16* dst_pixel = GetPixelAddress(gCurrentCanvas, x0, y0);
    int skip = (gCurrentCanvas->stride - w * 2) / 2;
    do {
        int n = w;
        do {
            *dst_pixel = pixel_color | (*dst_pixel & 0xF000);
            dst_pixel++;
        } while (--n > 0);
        dst_pixel += skip;
    } while (--h > 0);
}

void copy_16_to_16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void BlitCanvasRegion(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void CopyCanvasRegionWithFormatConversion(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void CopyCanvas32To16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void BlitAlphaSourceOver(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void AlphaBlitCanvasTo16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void AlphaBlitCanvas32(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);

void CopyCanvasRegion(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    if (gxIs16(src->fmt) && gxIs16(dst->fmt)) {
        copy_16_to_16(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (src->fmt == 5 && dst->fmt == 5) {
        BlitCanvasRegion(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (gxIs16(src->fmt) && dst->fmt == 5) {
        CopyCanvasRegionWithFormatConversion(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (src->fmt == 5 && gxIs16(dst->fmt)) {
        CopyCanvas32To16(src, x0, y0, x1, y1, dst, dx, dy);
    } else {
        GamePanic("unsupported copy (%d -> %d)", gxFmt(src), gxFmt(dst));
    }
}

void BlitCanvasAlpha(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    if (gxIs16(src->fmt) && gxIs16(dst->fmt)) {
        BlitAlphaSourceOver(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (src->fmt == 5 && dst->fmt == 5) {
        AlphaBlitCanvas32(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (src->fmt == 5 && gxIs16(dst->fmt)) {
        AlphaBlitCanvasTo16(src, x0, y0, x1, y1, dst, dx, dy);
    } else {
        GamePanic("unsupported alpha blit (%d -> %d)", gxFmt(src), gxFmt(dst));
    }
}

void copy_16_to_16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u16* src_pixel = GetPixelAddress(src, x0, y0);
    u16* dst_pixel = GetPixelAddress(dst, dx, dy);
    int copy_width = w;
    int copy_height = h;
    int sskip = (src->stride - copy_width * 2) / 2;
    int dskip = (dst->stride - copy_width * 2) / 2;
    do {
        int n = w;
        do {
            *dst_pixel++ = *src_pixel++;
        } while (--n > 0);
        src_pixel += sskip;
        dst_pixel += dskip;
    } while (--h > 0);
    if (src->fmt == dst->fmt) {
        return;
    }
    if (src->fmt == 4 && dst->fmt == 3) {
        src_pixel = GetPixelAddress(src, x0, y0);
        dst_pixel = GetPixelAddress(dst, dx, dy);
        w = copy_width;
        h = copy_height;
        sskip = (src->stride - copy_width * 2) / 2;
        dskip = (dst->stride - copy_width * 2) / 2;
        do {
            int n = w;
            do {
                u16 pixel = *src_pixel++;
                *dst_pixel++ = (pixel & 0x1F) | ((pixel >> 1) & 0x7FE0);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else if (src->fmt == 3 && dst->fmt == 4) {
        src_pixel = GetPixelAddress(src, x0, y0);
        dst_pixel = GetPixelAddress(dst, dx, dy);
        w = copy_width;
        h = copy_height;
        sskip = (src->stride - copy_width * 2) / 2;
        dskip = (dst->stride - copy_width * 2) / 2;
        do {
            int n = w;
            do {
                u16 pixel = *src_pixel++;
                *dst_pixel++ = ((pixel << 1) & 0xFFC0) | (((pixel << 1) & 0x400) >> 5) | (pixel & 0x1F);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else if (src->fmt == 1 && dst->fmt == 4) {
        src_pixel = GetPixelAddress(src, x0, y0);
        dst_pixel = GetPixelAddress(dst, dx, dy);
        w = copy_width;
        h = copy_height;
        sskip = (src->stride - copy_width * 2) / 2;
        dskip = (dst->stride - copy_width * 2) / 2;
        do {
            int n = w;
            do {
                u16 pixel = *src_pixel++;
                *dst_pixel++ = ((pixel & 0xF) << 1) | ((pixel << 3) & 0x780) | ((pixel << 4) & 0xF000);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else {
        GamePanic("copy_16_to_16: can't convert from %d to %d", src->fmt, dst->fmt);
    }
}

void BlitCanvasRegion(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u32* src_pixel = GetCanvasPixel32(src, x0, y0);
    u32* dst_pixel = GetCanvasPixel32(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;
    int dskip = (dst->stride - w * 4) / 4;
    do {
        int n = w;
        do {
            *dst_pixel++ = *src_pixel++;
        } while (--n > 0);
        src_pixel += sskip;
        dst_pixel += dskip;
    } while (--h > 0);
}

void CopyCanvasRegionWithFormatConversion(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u16* src_pixel = GetPixelAddress(src, x0, y0);
    u32* dst_pixel = GetCanvasPixel32(dst, dx, dy);
    int sskip = (src->stride - w * 2) / 2;
    int dskip = (dst->stride - w * 4) / 4;
    if (src->fmt == 4) {
        do {
            int n = w;
            do {
                *dst_pixel++ = ConvertRgb565ToArgb8888(*src_pixel++);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else if (src->fmt == 3) {
        do {
            int n = w;
            do {
                *dst_pixel++ = ConvertRgb5ToRgba8(*src_pixel++);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else {
        GamePanic("Can't copy from %d to %d", src->fmt, dst->fmt);
    }
}

static inline u32 gxReadPixel32(const u32* pixel) { return *pixel; }

void CopyCanvas32To16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u32* src_pixel = GetCanvasPixel32(src, x0, y0);
    u16* dst_pixel = GetPixelAddress(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;
    int dskip = (dst->stride - w * 2) / 2;
    if (dst->fmt == 3) {
        do {
            int n = w;
            do {
                u32 pixel = gxReadPixel32(src_pixel++);
                int r = (pixel >> 16) & 0xFF;
                int g = (pixel >> 8) & 0xFF;
                int b = pixel & 0xFF;
                *dst_pixel++ = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else if (dst->fmt == 4) {
        do {
            int n = w;
            do {
                u32 pixel = gxReadPixel32(src_pixel++);
                *dst_pixel++ = gxPack565((pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF, pixel & 0xFF);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else {
        GamePanic("Unsupported copy format: %d -> %d", src->fmt, dst->fmt);
    }
}

void BlitCanvasToScreen(gxCanvas* src, int x, int y) {
    if (gCurrentCanvas->flags & 4) {
        BlitCanvasToDisplay(src, x, y);
        return;
    }
    CopyCanvasRegion(src, 0, 0, src->w, src->h, gCurrentCanvas, x, y);
}

void DrawCanvasRegion(gxCanvas* src, int x, int y) { BlitCanvasAlpha(src, 0, 0, src->w, src->h, gCurrentCanvas, x, y); }

// ARGB4444 source over a 555/565 destination.
void BlitAlphaSourceOver(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u16* src_pixel = GetPixelAddress(src, x0, y0);
    u16* dst_pixel = GetPixelAddress(dst, dx, dy);
    int sskip = (src->stride - w * 2) / 2;
    int dskip = (dst->stride - w * 2) / 2;
    if (dst->fmt == 3) {
        do {
            int n = w;
            do {
                u16 pixel = *src_pixel++;
                int alpha = ((pixel >> 8) & 0xF0) >> 4;
                u32 inv_alpha = 15 - alpha;
                u8 b = (inv_alpha * ((*dst_pixel & 0x1F) << 3) + alpha * ((pixel & 0xF) << 4)) / 15;
                u8 r = (inv_alpha * ((*dst_pixel >> 7) & 0xF8) + alpha * ((pixel >> 4) & 0xF0)) / 15;
                u8 g = (inv_alpha * ((*dst_pixel >> 2) & 0xF8) + alpha * (pixel & 0xF0)) / 15;
                *dst_pixel++ = gxPack555(r, g, b);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else if (dst->fmt == 4) {
        do {
            int n = w;
            do {
                u16 pixel = *src_pixel++;
                u32 inv_alpha;
                int alpha = ((pixel >> 8) & 0xF0) >> 4;
                inv_alpha = 15 - alpha;
                u8 b = (inv_alpha * ((*dst_pixel & 0x1F) << 3) + alpha * ((pixel & 0xF) << 4)) / 15;
                u8 r = (inv_alpha * ((*dst_pixel >> 8) & 0xF8) + alpha * ((pixel >> 4) & 0xF0)) / 15;
                u8 g = (inv_alpha * ((*dst_pixel >> 3) & 0xFC) + alpha * (pixel & 0xF0)) / 15;
                *dst_pixel++ = gxPack565(r, g, b);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else {
        GamePanic("unsupported alpha blit format");
    }
}

// ARGB8888 source over a 555/565 destination.
// PROVISIONAL actual inverse-opacity operation; private API/name unproven.
static inline u32 RemainingOpacity(u32 alpha) { return 0xFF - alpha; }

void AlphaBlitCanvasTo16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u32* src_pixel = GetCanvasPixel32(src, x0, y0);
    u16* dst_pixel = GetPixelAddress(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;
    int dskip = (dst->stride - w * 2) / 2;
    u32 pixel;
    u32 alpha;
    if (dst->fmt == 3) {
        do {
            int n = w;
            do {
                pixel = *src_pixel++;
                alpha = pixel >> 24;
                u32 inv_alpha = 0xFF - alpha;
                u8 b = (inv_alpha * ((*dst_pixel & 0x1F) << 3) + alpha * (pixel & 0xFF)) / 0xFF;
                u8 r = (inv_alpha * ((*dst_pixel >> 7) & 0xF8) + alpha * ((pixel >> 16) & 0xFF)) / 0xFF;
                u8 g = (inv_alpha * ((*dst_pixel >> 2) & 0xF8) + alpha * ((pixel >> 8) & 0xFF)) / 0xFF;
                *dst_pixel++ = gxPack555(r, g, b);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else if (dst->fmt == 4) {
        int sourceRowBytes = sskip * 4;
        int destinationRowBytes = dskip * 2;
        do {
            u32 inv_alpha;
            int remaining = w;
            do {
                pixel = *src_pixel++;
                u8 dst_blue = ((*dst_pixel & 0x1F) << 3) + 1;
                u8 dst_red = ((*dst_pixel >> 8) & 0xF8) + 1;
                u8 dst_green = ((*dst_pixel >> 3) & 0xFC) + 1;
                alpha = pixel >> 24;
                inv_alpha = RemainingOpacity(alpha);
                u32 b = ((inv_alpha * dst_blue + alpha * (pixel & 0xFF)) * 0x10101) >> 24;
                u32 r = ((inv_alpha * dst_red + alpha * ((pixel >> 16) & 0xFF)) * 0x10101) >> 24;
                u32 g = ((inv_alpha * dst_green + alpha * ((pixel >> 8) & 0xFF)) * 0x10101) >> 24;
                *dst_pixel++ = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3);
            } while (--remaining > 0);
            src_pixel = (u32*)((u8*)src_pixel + sourceRowBytes);
            dst_pixel = (u16*)((u8*)dst_pixel + destinationRowBytes);
        } while (--h > 0);
    } else {
        GamePanic("unsupported alpha blit format");
    }
}

static inline u32 BlendCanvasARGBPixel(u32 src_pixel, u32 dst_pixel) {
    u32 alpha = src_pixel >> 24;
    u32 out;
    if (alpha == 0) {
        out = dst_pixel;
    } else if (alpha == 0xFF) {
        out = (src_pixel & 0xFFFFFF) | (dst_pixel & 0xFF000000);
    } else {
        u32 inv_alpha = RemainingOpacity(alpha);
        u8 r = dst_pixel >> 16;
        r = (inv_alpha * r + alpha * ((src_pixel >> 16) & 0xFF)) >> 8;
        u8 g = dst_pixel >> 8;
        g = (inv_alpha * g + alpha * ((src_pixel >> 8) & 0xFF)) >> 8;
        u8 b = (inv_alpha * (dst_pixel & 0xFF) + alpha * (src_pixel & 0xFF)) >> 8;
        r += r >> 7;
        g += g >> 7;
        b += b >> 7;
        out = (b | (dst_pixel & 0xFF000000)) | (g << 8 | r << 16);
    }
    return out;
}


void AlphaBlitCanvas32(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u32* src_pixel = GetCanvasPixel32(src, x0, y0);
    u32* dst_pixel = GetCanvasPixel32(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;
    int dskip = (dst->stride - w * 4) / 4;
    do {
        int n = w;
        do {
            u32 pixel = BlendCanvasARGBPixel(*src_pixel++, *dst_pixel);
            *dst_pixel++ = pixel;
        } while (--n > 0);
        src_pixel += sskip;
        dst_pixel += dskip;
    } while (--h > 0);
}

void DrawCanvasLine(int x0, int y0, int x1, int y1, u32 color) {
    int dx = x1 - x0;
    int dy = y1 - y0;
    if (dx == 0) {
        if (dy == 0) {
            return;
        }
        int step = y0 < y1 ? 1 : -1;
        for (; y0 * step < step * y1; y0 += step) {
            gxPoint(x0, y0, color);
        }
    } else if (dy == 0) {
        int step = x0 < x1 ? 1 : -1;
        for (; x0 * step < step * x1; x0 += step) {
            gxPoint(x0, y0, color);
        }
    } else if (abs(dx) < abs(dy)) {
        int step = y0 < y1 ? 1 : -1;
        float slope = (float)step * (float)dx / (float)dy;
        float x = (float)x0;
        for (; y0 != y1; y0 += step) {
            gxPoint((int)x, y0, color);
            x += slope;
        }
    } else {
        int step = x0 < x1 ? 1 : -1;
        float slope = (float)step * (float)dy / (float)dx;
        float y = (float)y0;
        for (; x0 != x1; x0 += step, y += slope) {
            gxPoint(x0, (int)y, color);
        }
    }
}

gxStamp* LoadStampWithVersionCheck(const char* name) {
    u8 swapped = 0;
    u32 size = 0;
    u32 ver;
    gxStamp* st = (gxStamp*)ResourceGet(name, 'STMP', &ver, &size, 0, &swapped);
    if (st) {
        if (ver != 3) {
            GamePanic("Wrong stamp version in \"%s\": %x (expecting %x)", name, ver, 3);
        }
        if (swapped) {
            SwapWord(&st->w);
            SwapWord(&st->h);
            SwapWord(&st->ox);
            SwapWord(&st->oy);
            SwapWord(&st->frames);
            SwapWord(&st->rows);
            SwapWord(&st->runs);
            u8** rows = (u8**)(st + 1);
            st->rows = rows;
            st->runs = (u8*)rows + st->h * st->frames * 4;
            for (int i = 0; i < st->h * st->frames; i++) {
                SwapWord(&st->rows[i]);
                st->rows[i] += (u32)st->runs;
            }
            for (int i = 0; i < 256; i++) {
                SwapWord(&st->pal8888[i]);
            }
        }
        return st;
    }
    return 0;
}

void FreeStamp(gxStamp* st) {
    if (st) {
        ReleaseResource(st);
    }
}

void DrawStampFrame(gxStamp* st, int x, int y, int frame, u16* pal) {
    int ox;
    int oy;
    int skip;
    int colStart;
    u16* lut;
    int row;
    int colEnd;
    int n;
    int opaque;
    u8* run;
    int col;
    int rowEnd;
    u8 k;
    gxCanvas* c = gCurrentCanvas;
    if (c->flags & 4) {
        return;
    }
    if (!st) {
        return;
    }
    if (frame >= st->frames) {
        return;
    }
    ox = x - st->ox;
    oy = y - st->oy;
    row = c->cy0 - oy < 0 ? 0 : c->cy0 - oy;
    rowEnd = st->h < c->cy1 - oy ? st->h : c->cy1 - oy;
    colStart = c->cx0 - ox < 0 ? 0 : c->cx0 - ox;
    colEnd = st->w < c->cx1 - ox ? st->w : c->cx1 - ox;
    if (pal) {
        if (c->fmt == 3) {
            lut = pal;
        } else {
            lut = pal + 0x100;
        }
    } else if (c->fmt == 3) {
        lut = st->pal555;
    } else {
        lut = st->pal565;
    }
    for (; row < rowEnd; row++) {
        run = st->rows[st->h * frame + row];
        u16* dst_pixel = GetPixelAddress(gCurrentCanvas, ox, row + oy);
    col = 0;
    while (col < colEnd) {
        n = *run++;
        if (n & 0x80) {
            n &= ~0x80;
            opaque = 1;
        } else {
            opaque = 0;
        }
        if (colEnd - col < n) {
            n = colEnd - col;
        }
        if (opaque && col < colStart) {
            skip = colStart - col;
            if (n < skip) {
                skip = n;
            }
            n -= skip;
            run += skip;
            dst_pixel += skip;
            col += skip;
        }
        if (opaque) {
            for (k = n; k != 0; k--) {
                *dst_pixel++ = lut[*run++];
                col++;
            }
        } else {
            col += n;
            dst_pixel += n;
        }
    }
    }
}

s32 GetStampWidth(gxStamp* st) {
    if (st) {
        return st->w;
    }
    return 0;
}

s32 GetStampHeight(gxStamp* st) {
    if (st) {
        return st->h;
    }
    return 0;
}

s32 GetStampFrameCount(gxStamp* st) {
    if (st) {
        return st->frames;
    }
    return 0;
}

void GetStampOffset(gxStamp* st, s32* ox, s32* oy) {
    if (!st) {
        *oy = 0;
        *ox = 0;
        return;
    }
    *ox = st->ox;
    *oy = st->oy;
}

void DrawCanvasText(int x, int y, const char* str, u32 color) {
    char ch;
    while ((ch = *str++) != 0) {
        if (ch < ' ' || (u8)ch > 0x7F) {
            DrawDebugTextCharacter(x, y, '#', color);
        } else {
            DrawDebugTextCharacter(x, y, ch, color);
        }
        x += 8;
    }
}

int GetDebugTextWidth(const char* str) { return strlen(str) * 8; }

int GetDebugTextHeight(void) { return 8; }

void DrawDebugTextCharacter(int x, int y, int ch, u32 color) {}

}  // extern "C"
