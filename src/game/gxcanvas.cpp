// Draw and copy pixels on a canvas. Loading screens and some disc error messages
// use the built-in font to draw letters directly into the picture shown on screen.
// 1. A canvas can own its pixels or use an existing picture. Draw points, lines and
//    filled rectangles on the current canvas. For each nonzero sample in a built-in
//    letter, draw a dot with the same brightness and neutral tint in both 16-bit halves.
// 2. For ordinary 16-bit pictures, supply two versions of the drawing color in one
//    32-bit value, RGB565 in the upper half and RGB555 in the lower half.
// 3. When copying between canvases, trim the copy to the destination's drawing area.
//    Skip as many source pixels on the left and top as were cut from the copy.
//    Some copies convert colors or blend by opacity. Blending a 16-bit picture
//    onto a 32-bit picture stops the game with an error.
// 4. The game can load both CANV pictures on the disc. Labels without a bitmap font use the
//    debug font's width of eight pixels per byte. Debug text takes space but shows no letters.
// Unused: the disc has no STMP stamps. Drawing one would skip transparent runs
// and take visible colors from a supplied palette or the stamp's own 256-color palette.
// Talks to: romfont, uiapi, window, vidsetup and res.
#include <stdlib.h>
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/gxcanvas.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include "game/stub15.h"


// An RLE stamp: per frame and row, a byte stream of runs (bit 7 set = opaque run of palette indices).
struct gxStamp {
    // Frame size in pixels.
    s32 w;            // offset 0x0
    s32 h;            // offset 0x4
    // Origin in the frame: it is drawn with its top left at (x - ox, y - oy).
    s32 ox;           // offset 0x8
    s32 oy;           // offset 0xC
    s32 frames;       // offset 0x10
    // Palette used on an RGB555 canvas, pal565 on others, when DrawStampFrame is given none.
    u16 pal555[256];  // offset 0x14
    u16 pal565[256];  // offset 0x214
    // Byte-swapped at load, never drawn with.
    u32 pal8888[256]; // offset 0x414
    // rows: h * frames run pointers, row r of frame f at h * f + r; runs: the run bytes, right after this table.
    u8** rows;        // offset 0x814
    u8* runs;         // offset 0x818
};

// Unused. Returns the signed format for point, copy and alpha blit panics. The game uses supported formats.
static inline s8 gxFmt(const gxCanvas* c) { return c->fmt; }
// Formats other than 5 and 6 are 16-bit, 2 bytes a pixel; format 5 is 32-bit, 4 bytes (gxBpp).
static inline int gxIs16(s8 fmt) { return fmt != 5 && fmt != 6; }
// Returns bytes per pixel for window storage. Mode 2 uses format 4 and gets two bytes. Format 5 would get four.
static inline int gxBpp(s8 fmt) { return fmt == 5 ? 4 : 2; }

// 5-5-5 and 5-6-5 packers; gxColor puts the 565 value in the high half of a color and the 555 value in the low half.
static inline u16 gxPack555(int r, int g, int b) { return ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3); }
// Packs the high five red, six green and five blue bits into a 16-bit RGB565 color.
static inline u16 gxPack565(int r, int g, int b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3); }
// Packs one color both ways, for the 16 palette constants below: format 4 takes the high RGB565 half, format 3 the low.
static inline u32 gxColor(u32 r, u32 g, u32 b) { return (gxPack565(r, g, b) << 16) | gxPack555(r, g, b); }
extern const u32 gColorBlack = gxColor(0, 0, 0);
extern const u32 gColorDarkBlue = gxColor(0, 0, 0xFF);  // second, the dark blue place; full blue like gColorBlue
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

CanvasDefault gCanvasDefaultFormat = {3};

void InitializeCanvasBuffer(gxCanvas* c, int w, int h, s8 fmt);
void DrawDebugTextCharacter(int x, int y, int ch, u32 color);

// Expand a 555 pixel to opaque 8888 (the low bits of each channel are left zero).
u32 ConvertRgb555ToArgb8888(u16 color) {
    return 0xFF000000 | ((color & 0x7C00) << 9) | ((color & 0x3E0) << 6) | ((color & 0x1F) << 3);
}

// Expands RGB565 to opaque ARGB8888 by filling the low bits of each color channel with zeros.
u32 ConvertRgb565ToArgb8888(u16 color) {
    return 0xFF000000 | ((color & 0xF800) << 8) | ((color & 0x7E0) << 5) | ((color & 0x1F) << 3);
}

// Allocate a w by h pixel buffer in gCanvasDefaultFormat: 3 (RGB555) until SetVideoMode sets it from the video mode, 4
// (RGB565) for mode 2, the only mode the game sets.
void SetCanvasSize(gxCanvas* c, int w, int h) { InitializeCanvasBuffer(c, w, h, gCanvasDefaultFormat.fmt); }

// Every canvas made here gets flags 0x82; the stride is the row size in bytes; the clip starts as the whole canvas.
void InitializeCanvasBuffer(gxCanvas* c, int w, int h, s8 fmt) {
    c->fmt = fmt;
    c->flags = 0x82;
    c->data = MemAlloc("canvas", w * h * gxBpp(fmt));
    c->w = w;
    c->h = h;
    c->stride = w * gxBpp(fmt);
    ResetCanvasClip(c);
}

// Frees the pixel buffer and zeros the whole canvas.
void FreeCanvasPixels(gxCanvas* c) {
    MemFreeType1(c->data);
    memset(c, 0, sizeof(gxCanvas));
}

// Load a "CANV" resource (version 1): a gxCanvas header, then the pixels. On the first fetch (ResourceGet's got), the
// header words are byte-swapped, data is pointed past the header, and each pixel's bytes R, G, B, A are turned into
// ARGB8888.
gxCanvas* gxCanvasGet(const char* name) {
    u32 ver;
    s32 size;
    bool swapped;
    gxCanvas* c = (gxCanvas*)ResourceGet(name, 'CANV', &ver, &size, 0, &swapped);
    if (c) {
        if (ver == 1) {
            if (swapped) {
                SwapWord(&c->data);
                SwapWord(&c->w);
                SwapWord(&c->h);
                SwapWord(&c->stride);
                SwapWord(&c->bounds.left);
                SwapWord(&c->bounds.top);
                SwapWord(&c->bounds.right);
                SwapWord(&c->bounds.bottom);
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

// Unused canvas resource cleanup would release the reference held by a window or a CVS image.
void ReleaseCanvas(gxCanvas* c) { ReleaseResource(c); }

// Set the clip rectangle, held inside the canvas.
void SetCanvasClip(gxCanvas* c, int x0, int y0, int x1, int y1) {
    c->bounds.left = x0 >= 0 ? x0 : 0;
    c->bounds.top = y0 >= 0 ? y0 : 0;
    c->bounds.right = MinI(x1, c->w);
    c->bounds.bottom = MinI(y1, c->h);
}

// Sets the clip bounds to the whole canvas.
void ResetCanvasClip(gxCanvas* c) {
    c->bounds.left = 0;
    c->bounds.top = 0;
    c->bounds.right = c->w;
    c->bounds.bottom = c->h;
}

// Makes c the canvas that drawing goes to and returns the previous one.
gxCanvas* SetCurrentCanvas(gxCanvas* c) {
    gxCanvas* old = gCurrentCanvas;
    gCurrentCanvas = c;
    return old;
}

// Address of a pixel in a 16-bit canvas (the stride is in bytes).
u16* GetCanvasPixel16(gxCanvas* c, int x, int y) { return (u16*)((u8*)c->data + x * 2 + c->stride * y); }

// Unused 32-bit canvas paths would locate a pixel by row stride and four bytes per column without clipping.
u32* GetCanvasPixel32(gxCanvas* c, int x, int y) { return (u32*)((u8*)c->data + x * 4 + c->stride * y); }

// Clip a rectangle to the canvas clip rect in place; returns 0 when nothing is left.
int ClipRectCoordinates(gxCanvas* c, int* x0, int* y0, int* x1, int* y1) {
    if (*x0 >= c->bounds.right) {
        return 0;
    }
    if (*y0 >= c->bounds.bottom) {
        return 0;
    }
    if (*x0 < c->bounds.left) {
        *x0 = c->bounds.left;
    }
    if (*y0 < c->bounds.top) {
        *y0 = c->bounds.top;
    }
    if (*x1 > c->bounds.right) {
        *x1 = c->bounds.right;
    }
    if (*y1 > c->bounds.bottom) {
        *y1 = c->bounds.bottom;
    }
    if (*x0 >= *x1) {
        return 0;
    }
    return *y0 < *y1;
}

// Whether the point is inside the canvas's clip bounds.
int IsPointInCanvas(gxCanvas* c, int x, int y) {
    if (x >= c->bounds.left && y >= c->bounds.top && x < c->bounds.right && y < c->bounds.bottom) {
        return 1;
    }
    return 0;
}

// Clips a w*h blit to (dx, dy) against the canvas clip rect, adjusting the source position to match.
int ClipBlitToCanvas(gxCanvas* c, int* dx, int* dy, int* sx, int* sy, int* w, int* h) {
    if (*dx + *w < c->bounds.left) {
        return 0;
    }
    if (*dy + *h < c->bounds.top) {
        return 0;
    }
    if (*dx >= c->bounds.right) {
        return 0;
    }
    if (*dy >= c->bounds.bottom) {
        return 0;
    }
    if (*dx < c->bounds.left) {
        int clip_delta = c->bounds.left - *dx;
        *sx += clip_delta;
        *w -= clip_delta;
        *dx = c->bounds.left;
    }
    if (*dy < c->bounds.top) {
        int clip_delta = c->bounds.top - *dy;
        *sy += clip_delta;
        *h -= clip_delta;
        *dy = c->bounds.top;
    }
    if (*dx + *w > c->bounds.right) {
        *w -= *dx + *w - c->bounds.right;
    }
    if (*dy + *h > c->bounds.bottom) {
        *h -= *dy + *h - c->bounds.bottom;
    }
    if (*w <= 0) {
        return 0;
    }
    return *h > 0;
}

void SetCanvasPixel16(int x, int y, u32 color);
void SetCanvasPixel32(int x, int y, u32 color);

// Plot a point on the current canvas. A display canvas (flag 0x4) is skipped; no canvas in the game sets that flag.
void gxPoint(int x, int y, u32 color) {
    gxCanvas* c = gCurrentCanvas;
    if (c->flags & 4) {
        return;
    }
    s8 fmt = c->fmt;
    if (gxIs16(fmt)) {
        SetCanvasPixel16(x, y, color);
    } else if (fmt == 5) {
        SetCanvasPixel32(x, y, color);
    } else {
        GamePanic("gxPoint: bad format %d", gxFmt(c));
    }
}

// Colors carry both forms: the high half goes to 565 canvases and the low half to 555 (format 3) canvases.
void SetCanvasPixel16(int x, int y, u32 color) {
    if (IsPointInCanvas(gCurrentCanvas, x, y)) {
        u16 pixel_color = color >> 16;
        if (gCurrentCanvas->fmt == 3) {
            pixel_color = color;
        }
        *GetCanvasPixel16(gCurrentCanvas, x, y) = pixel_color;
    }
}

// Converts the low 16 bits from RGB565 to opaque ARGB8888 with zero padding in each channel.
static inline u32 gx565To8888(u32 color) {
    return 0xFF000000 | ((color & 0xF800) << 8) | ((color & 0x7E0) << 5) | ((color & 0x1F) << 3);
}

// Writes one pixel of the current canvas if it is inside the clip bounds; the top 16 bits of color are taken as a
// 5-6-5 colour.
void SetCanvasPixel32(int x, int y, u32 color) {
    if (IsPointInCanvas(gCurrentCanvas, x, y)) {
        u32* dst_pixel = GetCanvasPixel32(gCurrentCanvas, x, y);
        *dst_pixel = gx565To8888(color >> 16);
    }
}

void FillCanvasRect16(int x0, int y0, int x1, int y1, u32 color);
void FillCanvasRect32(int x0, int y0, int x1, int y1, u32 color);
void FillCanvasRect4444(int x0, int y0, int x1, int y1, u32 color);

// Fill a rectangle on the current canvas, by format: 16-bit, ARGB4444 (format 1) or 32-bit.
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

// Fills the clipped rectangle of the current canvas (16 bit pixels) with the top 16 bits of color, or its low 16 bits
// for format 3.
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
    u16* dst_pixel = GetCanvasPixel16(gCurrentCanvas, x0, y0);
    int skip = (gCurrentCanvas->stride - w * 2) / 2;
    do {
        int n = w;
        do {
            *dst_pixel++ = pixel_color;
        } while (--n > 0);
        dst_pixel += skip;
    } while (--h > 0);
}

// Fills the clipped rectangle of the current canvas (32 bit pixels) with the top 16 bits of color taken as 5-6-5.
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
    u16* dst_pixel = GetCanvasPixel16(gCurrentCanvas, x0, y0);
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
void CopyCanvas32To32(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void CopyCanvas16To32(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void CopyCanvas32To16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void AlphaBlitCanvas4444To16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void AlphaBlitCanvas32To16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);
void AlphaBlitCanvas32(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy);

// Copy a rectangle between canvases by source and destination format: 16 to 16, 32 to 32, 16 to 32 and 32 to 16.
void CopyCanvasRegion(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    if (gxIs16(src->fmt) && gxIs16(dst->fmt)) {
        copy_16_to_16(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (src->fmt == 5 && dst->fmt == 5) {
        CopyCanvas32To32(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (gxIs16(src->fmt) && dst->fmt == 5) {
        CopyCanvas16To32(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (src->fmt == 5 && gxIs16(dst->fmt)) {
        CopyCanvas32To16(src, x0, y0, x1, y1, dst, dx, dy);
    } else {
        GamePanic("unsupported copy (%d -> %d)", gxFmt(src), gxFmt(dst));
    }
}

// Alpha blit between canvases (16 to 16, 32 to 32, 32 to 16); a 16-bit source is read as ARGB4444.
void BlitCanvasAlpha(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    if (gxIs16(src->fmt) && gxIs16(dst->fmt)) {
        AlphaBlitCanvas4444To16(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (src->fmt == 5 && dst->fmt == 5) {
        AlphaBlitCanvas32(src, x0, y0, x1, y1, dst, dx, dy);
    } else if (src->fmt == 5 && gxIs16(dst->fmt)) {
        AlphaBlitCanvas32To16(src, x0, y0, x1, y1, dst, dx, dy);
    } else {
        GamePanic("unsupported alpha blit (%d -> %d)", gxFmt(src), gxFmt(dst));
    }
}

// Clipped row-by-row copy of 16-bit pixels.
void copy_16_to_16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u16* src_pixel = GetCanvasPixel16(src, x0, y0);
    u16* dst_pixel = GetCanvasPixel16(dst, dx, dy);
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
    // For a format change, reread the source and overwrite the raw copy with converted pixels
    if (src->fmt == 4 && dst->fmt == 3) {
        src_pixel = GetCanvasPixel16(src, x0, y0);
        dst_pixel = GetCanvasPixel16(dst, dx, dy);
        w = copy_width;
        h = copy_height;
        sskip = (src->stride - copy_width * 2) / 2;
        dskip = (dst->stride - copy_width * 2) / 2;
        do {
            int n = w;
            do {
                u16 pixel = *src_pixel++;
                *dst_pixel++ = (pixel & 0x1F) | ((pixel >> 1) & 0x7FE0);  // blue in the low five bits
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else if (src->fmt == 3 && dst->fmt == 4) {
        src_pixel = GetCanvasPixel16(src, x0, y0);
        dst_pixel = GetCanvasPixel16(dst, dx, dy);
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
        src_pixel = GetCanvasPixel16(src, x0, y0);
        dst_pixel = GetCanvasPixel16(dst, dx, dy);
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

// Copies the region of src (32 bit pixels) to (dx, dy) of dst (also 32 bit), clipped to dst.
void CopyCanvas32To32(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u32* src_pixel = GetCanvasPixel32(src, x0, y0);
    u32* dst_pixel = GetCanvasPixel32(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;  // four bytes per pixel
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

// Clips to the destination first. For a nonempty blit, RGB565 and RGB555
// convert to ARGB8888. Other source formats trigger GamePanic.
void CopyCanvas16To32(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx,
                                          int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u16* src_pixel = GetCanvasPixel16(src, x0, y0);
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
                *dst_pixel++ = ConvertRgb555ToArgb8888(*src_pixel++);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else {
        GamePanic("Can't copy from %d to %d", src->fmt, dst->fmt);
    }
}

// Unused: no menu creates the control that copies a canvas into another image. To copy a 32-bit pixel
// to RGB555, this would keep the top five bits each of red, green and blue and discard the opacity.
static inline u16 ConvertArgb8888ToRgb555(u32 pixel) {
    return gxPack555((pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF, pixel & 0xFF);
}
// Drops alpha and packs the high bits of red, green and blue into RGB565.
static inline u16 ConvertArgb8888ToRgb565(u32 pixel) {
    return gxPack565((pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF, pixel & 0xFF);
}

// Copies a 32 bit ARGB region into a 16 bit canvas, converting to 5-5-5 (format 3) or 5-6-5 (format 4); any other
// format is a fatal error.
void CopyCanvas32To16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u32* src_pixel = GetCanvasPixel32(src, x0, y0);
    u16* dst_pixel = GetCanvasPixel16(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;
    int dskip = (dst->stride - w * 2) / 2;
    if (dst->fmt == 3) {
        do {
            int n = w;
            do {
                *dst_pixel++ = ConvertArgb8888ToRgb555(*src_pixel++);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else if (dst->fmt == 4) {
        do {
            int n = w;
            do {
                *dst_pixel++ = ConvertArgb8888ToRgb565(*src_pixel++);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else {
        GamePanic("Unsupported copy format: %d -> %d", src->fmt, dst->fmt);
    }
}

// Copy all of src to the current canvas at (x, y). A display canvas (flag 0x4) goes to BlitCanvasToDisplay instead,
// which is empty in the game; no canvas sets that flag.
void CopyCanvasToCurrent(gxCanvas* src, int x, int y) {
    if (gCurrentCanvas->flags & 4) {
        BlitCanvasToDisplay(src, x, y);
        return;
    }
    CopyCanvasRegion(src, 0, 0, src->w, src->h, gCurrentCanvas, x, y);
}

// Alpha-blit a whole canvas onto the current one.
void AlphaBlitCanvasToCurrent(gxCanvas* src, int x, int y) {
    BlitCanvasAlpha(src, 0, 0, src->w, src->h, gCurrentCanvas, x, y);
}

// ARGB4444 source over a 555/565 destination.
void AlphaBlitCanvas4444To16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u16* src_pixel = GetCanvasPixel16(src, x0, y0);
    u16* dst_pixel = GetCanvasPixel16(dst, dx, dy);
    int sskip = (src->stride - w * 2) / 2;
    int dskip = (dst->stride - w * 2) / 2;
    if (dst->fmt == 3) {
        do {
            int n = w;
            do {
                u16 pixel = *src_pixel++;
                int alpha = ((pixel >> 8) & 0xF0) >> 4;
                u32 inv_alpha = 15 - alpha;  // maximum four-bit alpha
                u8 r = (inv_alpha * ((*dst_pixel >> 7) & 0xF8) + alpha * ((pixel >> 4) & 0xF0)) / 15;
                u8 g = (inv_alpha * ((*dst_pixel >> 2) & 0xF8) + alpha * (pixel & 0xF0)) / 15;
                u8 b = (inv_alpha * ((*dst_pixel & 0x1F) << 3) + alpha * ((pixel & 0xF) << 4)) / 15;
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
                u8 r = (inv_alpha * ((*dst_pixel >> 8) & 0xF8) + alpha * ((pixel >> 4) & 0xF0)) / 15;
                u8 g = (inv_alpha * ((*dst_pixel >> 3) & 0xFC) + alpha * (pixel & 0xF0)) / 15;
                u8 b = (inv_alpha * ((*dst_pixel & 0x1F) << 3) + alpha * ((pixel & 0xF) << 4)) / 15;
                *dst_pixel++ = gxPack565(r, g, b);
            } while (--n > 0);
            src_pixel += sskip;
            dst_pixel += dskip;
        } while (--h > 0);
    } else {
        GamePanic("unsupported alpha blit format");
    }
}

// Returns the destination blend weight (255 - alpha).
static inline u32 RemainingOpacity(u32 alpha) { return 0xFF - alpha; }

// Blends a 32 bit ARGB region over a 16 bit canvas by the source alpha (format 3 or 4); any other format is a fatal
// error.
void AlphaBlitCanvas32To16(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u32* src_pixel = GetCanvasPixel32(src, x0, y0);
    u16* dst_pixel = GetCanvasPixel16(dst, dx, dy);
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
                u8 r = (inv_alpha * ((*dst_pixel >> 7) & 0xF8) + alpha * ((pixel >> 16) & 0xFF)) / 0xFF;
                u8 g = (inv_alpha * ((*dst_pixel >> 2) & 0xF8) + alpha * ((pixel >> 8) & 0xFF)) / 0xFF;
                u8 b = (inv_alpha * ((*dst_pixel & 0x1F) << 3) + alpha * (pixel & 0xFF)) / 0xFF;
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
                u32 r = ((inv_alpha * dst_red + alpha * ((pixel >> 16) & 0xFF)) * 0x10101) >> 24;
                u32 g = ((inv_alpha * dst_green + alpha * ((pixel >> 8) & 0xFF)) * 0x10101) >> 24;
                u32 b = ((inv_alpha * dst_blue + alpha * (pixel & 0xFF)) * 0x10101) >> 24;
                *dst_pixel++ = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3);
            } while (--remaining > 0);
            src_pixel = (u32*)((u8*)src_pixel + sourceRowBytes);
            dst_pixel = (u16*)((u8*)dst_pixel + destinationRowBytes);
        } while (--h > 0);
    } else {
        GamePanic("unsupported alpha blit format");
    }
}

// Source-over for one 8888 pixel: alpha 0 keeps the destination, 0xFF takes the source color; destination alpha stays.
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
        r = (inv_alpha * r + alpha * ((src_pixel >> 16) & 0xFF)) >> 8;  // mask to one color byte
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


// Blends a 32 bit ARGB region over a 32 bit canvas.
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

// Line drawn by stepping along the longer axis one pixel at a time; the end point is not drawn.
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
        float slope = (float)step * (float)dx / dy;
        float x = x0;
        for (; y0 != y1; y0 += step) {
            gxPoint((int)x, y0, color);
            x += slope;
        }
    } else {
        int step = x0 < x1 ? 1 : -1;
        float slope = (float)step * (float)dy / dx;
        float y = y0;
        for (; x0 != x1; x0 += step, y += slope) {
            gxPoint(x0, (int)y, color);
        }
    }
}

// Load an "STMP" resource (version 3). On the first fetch (ResourceGet's got), the header words and the 8888 palette
// are byte-swapped, rows and runs are pointed past the header, and each row offset (from the start of the runs) becomes
// a pointer.
gxStamp* LoadStampWithVersionCheck(const char* name) {
    bool swapped = 0;
    s32 size = 0;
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
            SwapWords(st->pal8888, 256);
        }
        return st;
    }
    return 0;
}

// Releases the stamp (nothing for NULL).
void FreeStamp(gxStamp* st) {
    if (st) {
        ReleaseResource(st);
    }
}

// Draw one stamp frame at (x, y) on the current 16-bit canvas, shifted by the stamp's own offset. pal, if given, holds
// the 555 palette then the 565 palette (256 entries each) in place of the stamp's.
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
    // Clip the stamp bounds against the active canvas and pick the 555 or 565 palette.
    ox = x - st->ox;
    oy = y - st->oy;
    row = c->bounds.top - oy < 0 ? 0 : c->bounds.top - oy;
    rowEnd = st->h < c->bounds.bottom - oy ? st->h : c->bounds.bottom - oy;
    colStart = c->bounds.left - ox < 0 ? 0 : c->bounds.left - ox;
    colEnd = st->w < c->bounds.right - ox ? st->w : c->bounds.right - ox;
    if (pal) {
        if (c->fmt == 3) {  // RGB555 canvas
            lut = pal;
        } else {
            lut = pal + 0x100;
        }
    } else if (c->fmt == 3) {
        lut = st->pal555;
    } else {
        lut = st->pal565;
    }
    // Decode each RLE scanline, clipping left-edge pixels and skipping transparent runs.
    for (; row < rowEnd; row++) {
        run = st->rows[st->h * frame + row];
        u16* dst_pixel = GetCanvasPixel16(gCurrentCanvas, ox, row + oy);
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

// The stamp's width; 0 for NULL.
s32 GetStampWidth(gxStamp* st) {
    if (st) {
        return st->w;
    }
    return 0;
}

// The stamp's height; 0 for NULL.
s32 GetStampHeight(gxStamp* st) {
    if (st) {
        return st->h;
    }
    return 0;
}

// The stamp's frame count; 0 for NULL.
s32 GetStampFrameCount(gxStamp* st) {
    if (st) {
        return st->frames;
    }
    return 0;
}

// The stamp's offset; (0, 0) for NULL.
void GetStampOffset(gxStamp* st, s32* ox, s32* oy) {
    if (!st) {
        *oy = 0;
        *ox = 0;
        return;
    }
    *ox = st->ox;
    *oy = st->oy;
}

// Debug text, 8 pixels a character; characters outside 0x20 to 0x7F are drawn as '#'. DrawDebugTextCharacter is empty
// in the game, so nothing is drawn.
void DrawDebugText(int x, int y, const char* str, u32 color) {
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

// Counts eight pixels per byte for a missing font. Style bounds measure "X" this way. The prefix fallback is unused.
int GetDebugTextWidth(const char* str) { return strlen(str) * 8; }

// Unused null-font ascent fallback returns the debug glyph height of eight pixels.
int GetDebugTextHeight(void) { return 8; }

// Empty in the game: debug text draws nothing.
void DrawDebugTextCharacter(int x, int y, int ch, u32 color) {}
