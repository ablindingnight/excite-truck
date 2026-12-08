// gx canvases (0x802C2CAC-0x802C5130): software pixel buffers in 16-bit (1 = ARGB4444, 3 = RGB555,
// 4 = RGB565) or 32-bit (5 = ARGB8888) formats, with a clip rect, a current-canvas pointer for point/
// rect/line drawing, format-converting copies and alpha blits between canvases, "CANV" resources, and
// RLE-encoded "STMP" stamps drawn through a 256-entry palette. Colours are passed as a pair of 16-bit
// values (565 in the high half, 555 in the low half). Names are guesses apart from the strings.
#include "game/common.h"
#include "game/blendpair.h"
#include "game/gxcanvas.h"
#include "game/byteswap.h"

extern "C" {
void* MemAllocType1(const char* tag, s32 size);  // MemAlloc
void MemFreeType1(void* p);                     // MemFree
void* ResourceGet(const char* name, u32 tag, u32* version, u32* size, int flags, u8* swapped);
void ReleaseResource(void* res);
void fn_802DB2C8(void* src, int x, int y);
void GamePanic(const char* fmt, ...);  // fatal
void* memset(void* dst, int c, u32 n);
u32 strlen(const char* s);
int abs(int x);
}

struct gxCanvas {
    s8 fmt;     // offset 0x0
    u8 flags;   // offset 0x1
    void* data; // offset 0x4
    s32 w;      // offset 0x8
    s32 h;      // offset 0xC
    s32 stride; // offset 0x10
    s32 cx0;    // offset 0x14
    s32 cy0;    // offset 0x18
    s32 cx1;    // offset 0x1C
    s32 cy1;    // offset 0x20
};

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
ModuleTag lbl_8055FBB0;
static const u16 lbl_8055FBB8 = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055FBBA = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055FBBC = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
extern const u32 lbl_8055FBC0 = gxColor(0, 0, 0);
extern const u32 lbl_8055FBC4 = gxColor(0, 0, 0xFF);
extern const u32 lbl_8055FBC8 = gxColor(0, 0x7F, 0);
extern const u32 lbl_8055FBCC = gxColor(0, 0x7F, 0x7F);
extern const u32 lbl_8055FBD0 = gxColor(0x7F, 0, 0);
extern const u32 lbl_8055FBD4 = gxColor(0x7F, 0, 0x7F);
extern const u32 lbl_8055FBD8 = gxColor(0x7F, 0x7F, 0);
extern const u32 lbl_8055FBDC = gxColor(0x7F, 0x7F, 0x7F);
extern const u32 lbl_8055FBE0 = gxColor(0x40, 0x40, 0x40);
extern const u32 lbl_8055FBE4 = gxColor(0, 0, 0xFF);
extern const u32 lbl_8055FBE8 = gxColor(0, 0xFF, 0);
extern const u32 lbl_8055FBEC = gxColor(0, 0xFF, 0xFF);
extern const u32 lbl_8055FBF0 = gxColor(0xFF, 0, 0);
extern const u32 lbl_8055FBF4 = gxColor(0xFF, 0, 0xFF);
extern const u32 lbl_8055FBF8 = gxColor(0xFF, 0xFF, 0);
extern const u32 lbl_8055FBFC = gxColor(0xFF, 0xFF, 0xFF);
gxCanvas* gCurrentCanvas;

// Default canvas format (vidsetup writes it). 8-aligned type: retail .sdata keeps the "canvas" literal at +8,
// after 7 zero bytes (user-approved layout 2026-12-01; the struct form itself is unproven).
struct CanvasDefault {
    s8 fmt;
} __attribute__((aligned(8)));
CanvasDefault lbl_8055CFF8 = {3};

extern "C" {

void InitializeCanvasBuffer(gxCanvas* c, int w, int h, s8 fmt);
void SetCanvasCoordinates(gxCanvas* c);
void fn_802C5024(int x, int y, int ch, u32 color);

u32 ConvertRgb5ToRgba8(u16 c) { return 0xFF000000 | ((c & 0x7C00) << 9) | ((c & 0x3E0) << 6) | ((c & 0x1F) << 3); }

u32 ConvertRgb565ToArgb8888(u16 c) { return 0xFF000000 | ((c & 0xF800) << 8) | ((c & 0x7E0) << 5) | ((c & 0x1F) << 3); }

void SetCanvasSize(gxCanvas* c, int w, int h) { InitializeCanvasBuffer(c, w, h, lbl_8055CFF8.fmt); }

void InitializeCanvasBuffer(gxCanvas* c, int w, int h, s8 fmt) {
    c->fmt = fmt;
    c->flags = 0x82;
    c->data = MemAllocType1("canvas", w * h * gxBpp(fmt));
    c->w = w;
    c->h = h;
    c->stride = w * gxBpp(fmt);
    SetCanvasCoordinates(c);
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
                SwapWordV(&c->data);
                SwapWordV(&c->w);
                SwapWordV(&c->h);
                SwapWordV(&c->stride);
                SwapWordV(&c->cx0);
                SwapWordV(&c->cy0);
                SwapWordV(&c->cx1);
                SwapWordV(&c->cy1);
                u32* p = (u32*)(c + 1);
                c->data = p;
                for (int y = 0; y < c->h; y++) {
                    for (int x = 0; x < c->w; x++) {
                        *p = (*p >> 8) | (*p << 24);
                        p++;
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

void fn_802C2FC4(gxCanvas* c) { ReleaseResource(c); }

void ClampCanvasCoordinates(gxCanvas* c, int x0, int y0, int x1, int y1) {
    c->cx0 = x0 >= 0 ? x0 : 0;
    c->cy0 = y0 >= 0 ? y0 : 0;
    c->cx1 = x1 < c->w ? x1 : c->w;
    c->cy1 = y1 < c->h ? y1 : c->h;
}

void SetCanvasCoordinates(gxCanvas* c) {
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
        int d = c->cx0 - *dx;
        *sx += d;
        *w -= d;
        *dx = c->cx0;
    }
    if (*dy < c->cy0) {
        int d = c->cy0 - *dy;
        *sy += d;
        *h -= d;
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
        u16 v = color >> 16;
        if (gCurrentCanvas->fmt == 3) {
            v = color;
        }
        *GetPixelAddress(gCurrentCanvas, x, y) = v;
    }
}

static inline u32 gx565To8888(u32 c) { return 0xFF000000 | ((c & 0xF800) << 8) | ((c & 0x7E0) << 5) | ((c & 0x1F) << 3); }

void SetPixelColor(int x, int y, u32 color) {
    if (IsPointInCanvas(gCurrentCanvas, x, y)) {
        u32* p = GetCanvasPixel32(gCurrentCanvas, x, y);
        *p = gx565To8888(color >> 16);
    }
}

void DrawFilledRectangle(int x0, int y0, int x1, int y1, u32 color);
void DrawRectangleFilled(int x0, int y0, int x1, int y1, u32 color);
void DrawColoredRectangle(int x0, int y0, int x1, int y1, u32 color);

void FillCanvasRect(int x0, int y0, int x1, int y1, u32 color) {
    gxCanvas* c = gCurrentCanvas;
    if (gxIs16(c->fmt)) {
        if (c->fmt != 1) {
            DrawFilledRectangle(x0, y0, x1, y1, color);
        } else {
            DrawColoredRectangle(x0, y0, x1, y1, color);
        }
    } else if (c->fmt == 5) {
        DrawRectangleFilled(x0, y0, x1, y1, color);
    }
}

void DrawFilledRectangle(int x0, int y0, int x1, int y1, u32 color) {
    if (x1 == x0 || y1 == y0) {
        return;
    }
    if (!ClipRectCoordinates(gCurrentCanvas, &x0, &y0, &x1, &y1)) {
        return;
    }
    u16 v = color >> 16;
    int w = x1 - x0;
    int h = y1 - y0;
    if (gCurrentCanvas->fmt == 3) {
        v = color;
    }
    u16* p = GetPixelAddress(gCurrentCanvas, x0, y0);
    int skip = (gCurrentCanvas->stride - w * 2) / 2;
    do {
        int n = w;
        do {
            *p++ = v;
        } while (--n > 0);
        p += skip;
    } while (--h > 0);
}

void DrawRectangleFilled(int x0, int y0, int x1, int y1, u32 color) {
    if (x1 == x0 || y1 == y0) {
        return;
    }
    if (!ClipRectCoordinates(gCurrentCanvas, &x0, &y0, &x1, &y1)) {
        return;
    }
    u32 v;
    int w = x1 - x0;
    int h = y1 - y0;
    v = gx565To8888(color >> 16);
    u32* p = GetCanvasPixel32(gCurrentCanvas, x0, y0);
    int skip = (gCurrentCanvas->stride - w * 4) / 4;
    do {
        int n = w;
        do {
            *p++ = v;
        } while (--n > 0);
        p += skip;
    } while (--h > 0);
}

// ARGB4444: replaces the colour and keeps the destination alpha.
void DrawColoredRectangle(int x0, int y0, int x1, int y1, u32 color) {
    if (x1 == x0 || y1 == y0) {
        return;
    }
    if (!ClipRectCoordinates(gCurrentCanvas, &x0, &y0, &x1, &y1)) {
        return;
    }
    u16 v;
    int w = x1 - x0;
    int h = y1 - y0;
    int b = (color & 0x1F) << 3;
    v = (b >> 4) | (((color >> 2) & 0xF0) | ((color >> 3) & 0xF00));
    u16* p = GetPixelAddress(gCurrentCanvas, x0, y0);
    int skip = (gCurrentCanvas->stride - w * 2) / 2;
    do {
        int n = w;
        do {
            *p = v | (*p & 0xF000);
            p++;
        } while (--n > 0);
        p += skip;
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
    u16* s = GetPixelAddress(src, x0, y0);
    u16* d = GetPixelAddress(dst, dx, dy);
    int cw = w;
    int ch = h;
    int sskip = (src->stride - cw * 2) / 2;
    int dskip = (dst->stride - cw * 2) / 2;
    do {
        int n = w;
        do {
            *d++ = *s++;
        } while (--n > 0);
        s += sskip;
        d += dskip;
    } while (--h > 0);
    if (src->fmt == dst->fmt) {
        return;
    }
    if (src->fmt == 4 && dst->fmt == 3) {
        s = GetPixelAddress(src, x0, y0);
        d = GetPixelAddress(dst, dx, dy);
        w = cw;
        h = ch;
        sskip = (src->stride - cw * 2) / 2;
        dskip = (dst->stride - cw * 2) / 2;
        do {
            int n = w;
            do {
                u16 p = *s++;
                *d++ = (p & 0x1F) | ((p >> 1) & 0x7FE0);
            } while (--n > 0);
            s += sskip;
            d += dskip;
        } while (--h > 0);
    } else if (src->fmt == 3 && dst->fmt == 4) {
        s = GetPixelAddress(src, x0, y0);
        d = GetPixelAddress(dst, dx, dy);
        w = cw;
        h = ch;
        sskip = (src->stride - cw * 2) / 2;
        dskip = (dst->stride - cw * 2) / 2;
        do {
            int n = w;
            do {
                u16 p = *s++;
                *d++ = ((p << 1) & 0xFFC0) | (((p << 1) & 0x400) >> 5) | (p & 0x1F);
            } while (--n > 0);
            s += sskip;
            d += dskip;
        } while (--h > 0);
    } else if (src->fmt == 1 && dst->fmt == 4) {
        s = GetPixelAddress(src, x0, y0);
        d = GetPixelAddress(dst, dx, dy);
        w = cw;
        h = ch;
        sskip = (src->stride - cw * 2) / 2;
        dskip = (dst->stride - cw * 2) / 2;
        do {
            int n = w;
            do {
                u16 p = *s++;
                *d++ = ((p & 0xF) << 1) | ((p << 3) & 0x780) | ((p << 4) & 0xF000);
            } while (--n > 0);
            s += sskip;
            d += dskip;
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
    u32* s = GetCanvasPixel32(src, x0, y0);
    u32* d = GetCanvasPixel32(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;
    int dskip = (dst->stride - w * 4) / 4;
    do {
        int n = w;
        do {
            *d++ = *s++;
        } while (--n > 0);
        s += sskip;
        d += dskip;
    } while (--h > 0);
}

void CopyCanvasRegionWithFormatConversion(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u16* s = GetPixelAddress(src, x0, y0);
    u32* d = GetCanvasPixel32(dst, dx, dy);
    int sskip = (src->stride - w * 2) / 2;
    int dskip = (dst->stride - w * 4) / 4;
    if (src->fmt == 4) {
        do {
            int n = w;
            do {
                *d++ = ConvertRgb565ToArgb8888(*s++);
            } while (--n > 0);
            s += sskip;
            d += dskip;
        } while (--h > 0);
    } else if (src->fmt == 3) {
        do {
            int n = w;
            do {
                *d++ = ConvertRgb5ToRgba8(*s++);
            } while (--n > 0);
            s += sskip;
            d += dskip;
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
    u32* s = GetCanvasPixel32(src, x0, y0);
    u16* d = GetPixelAddress(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;
    int dskip = (dst->stride - w * 2) / 2;
    if (dst->fmt == 3) {
        do {
            int n = w;
            do {
                u32 p = gxReadPixel32(s++);
                int r = (p >> 16) & 0xFF;
                int g = (p >> 8) & 0xFF;
                int b = p & 0xFF;
                *d++ = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
            } while (--n > 0);
            s += sskip;
            d += dskip;
        } while (--h > 0);
    } else if (dst->fmt == 4) {
        do {
            int n = w;
            do {
                u32 p = gxReadPixel32(s++);
                *d++ = gxPack565((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF);
            } while (--n > 0);
            s += sskip;
            d += dskip;
        } while (--h > 0);
    } else {
        GamePanic("Unsupported copy format: %d -> %d", src->fmt, dst->fmt);
    }
}

void BlitCanvasToScreen(gxCanvas* src, int x, int y) {
    if (gCurrentCanvas->flags & 4) {
        fn_802DB2C8(src, x, y);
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
    u16* s = GetPixelAddress(src, x0, y0);
    u16* d = GetPixelAddress(dst, dx, dy);
    int sskip = (src->stride - w * 2) / 2;
    int dskip = (dst->stride - w * 2) / 2;
    if (dst->fmt == 3) {
        do {
            int n = w;
            do {
                u16 p = *s++;
                int a = ((p >> 8) & 0xF0) >> 4;
                u32 ia = 15 - a;
                u8 b = (ia * ((*d & 0x1F) << 3) + a * ((p & 0xF) << 4)) / 15;
                u8 r = (ia * ((*d >> 7) & 0xF8) + a * ((p >> 4) & 0xF0)) / 15;
                u8 g = (ia * ((*d >> 2) & 0xF8) + a * (p & 0xF0)) / 15;
                *d++ = gxPack555(r, g, b);
            } while (--n > 0);
            s += sskip;
            d += dskip;
        } while (--h > 0);
    } else if (dst->fmt == 4) {
        do {
            int n = w;
            do {
                u16 p = *s++;
                u32 ia;
                int a = ((p >> 8) & 0xF0) >> 4;
                ia = 15 - a;
                u8 b = (ia * ((*d & 0x1F) << 3) + a * ((p & 0xF) << 4)) / 15;
                u8 r = (ia * ((*d >> 8) & 0xF8) + a * ((p >> 4) & 0xF0)) / 15;
                u8 g = (ia * ((*d >> 3) & 0xFC) + a * (p & 0xF0)) / 15;
                *d++ = gxPack565(r, g, b);
            } while (--n > 0);
            s += sskip;
            d += dskip;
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
    u32* s = GetCanvasPixel32(src, x0, y0);
    u16* d = GetPixelAddress(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;
    int dskip = (dst->stride - w * 2) / 2;
    u32 p;
    u32 a;
    if (dst->fmt == 3) {
        do {
            int n = w;
            do {
                p = *s++;
                a = p >> 24;
                u32 ia = 0xFF - a;
                u8 b = (ia * ((*d & 0x1F) << 3) + a * (p & 0xFF)) / 0xFF;
                u8 r = (ia * ((*d >> 7) & 0xF8) + a * ((p >> 16) & 0xFF)) / 0xFF;
                u8 g = (ia * ((*d >> 2) & 0xF8) + a * ((p >> 8) & 0xFF)) / 0xFF;
                *d++ = gxPack555(r, g, b);
            } while (--n > 0);
            s += sskip;
            d += dskip;
        } while (--h > 0);
    } else if (dst->fmt == 4) {
        int sourceRowBytes = sskip * 4;
        int destinationRowBytes = dskip * 2;
        do {
            u32 ia;
            int remaining = w;
            do {
                p = *s++;
                u8 qb = ((*d & 0x1F) << 3) + 1;
                u8 qr = ((*d >> 8) & 0xF8) + 1;
                u8 qg = ((*d >> 3) & 0xFC) + 1;
                a = p >> 24;
                ia = RemainingOpacity(a);
                u32 b = ((ia * qb + a * (p & 0xFF)) * 0x10101) >> 24;
                u32 r = ((ia * qr + a * ((p >> 16) & 0xFF)) * 0x10101) >> 24;
                u32 g = ((ia * qg + a * ((p >> 8) & 0xFF)) * 0x10101) >> 24;
                *d++ = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3);
            } while (--remaining > 0);
            s = (u32*)((u8*)s + sourceRowBytes);
            d = (u16*)((u8*)d + destinationRowBytes);
        } while (--h > 0);
    } else {
        GamePanic("unsupported alpha blit format");
    }
}

static inline u32 BlendCanvasARGBPixel(u32 p, u32 q) {
    u32 a = p >> 24;
    u32 out;
    if (a == 0) {
        out = q;
    } else if (a == 0xFF) {
        out = (p & 0xFFFFFF) | (q & 0xFF000000);
    } else {
        u32 ia = RemainingOpacity(a);
        u8 r = q >> 16;
        r = (ia * r + a * ((p >> 16) & 0xFF)) >> 8;
        u8 g = q >> 8;
        g = (ia * g + a * ((p >> 8) & 0xFF)) >> 8;
        u8 b = (ia * (q & 0xFF) + a * (p & 0xFF)) >> 8;
        r += r >> 7;
        g += g >> 7;
        b += b >> 7;
        out = (b | (q & 0xFF000000)) | (g << 8 | r << 16);
    }
    return out;
}


void AlphaBlitCanvas32(gxCanvas* src, int x0, int y0, int x1, int y1, gxCanvas* dst, int dx, int dy) {
    int w = x1 - x0;
    int h = y1 - y0;
    if (!ClipBlitToCanvas(dst, &dx, &dy, &x0, &y0, &w, &h)) {
        return;
    }
    u32* s = GetCanvasPixel32(src, x0, y0);
    u32* d = GetCanvasPixel32(dst, dx, dy);
    int sskip = (src->stride - w * 4) / 4;
    int dskip = (dst->stride - w * 4) / 4;
    do {
        int n = w;
        do {
            u32 pixel = BlendCanvasARGBPixel(*s++, *d);
            *d++ = pixel;
        } while (--n > 0);
        s += sskip;
        d += dskip;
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
            SwapWordV(&st->w);
            SwapWordV(&st->h);
            SwapWordV(&st->ox);
            SwapWordV(&st->oy);
            SwapWordV(&st->frames);
            SwapWordV(&st->rows);
            SwapWordV(&st->runs);
            u8** rows = (u8**)(st + 1);
            st->rows = rows;
            st->runs = (u8*)rows + st->h * st->frames * 4;
            for (int i = 0; i < st->h * st->frames; i++) {
                SwapWordV(&st->rows[i]);
                st->rows[i] += (u32)st->runs;
            }
            for (int i = 0; i < 256; i++) {
                SwapWordV(&st->pal8888[i]);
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
        u16* d = GetPixelAddress(gCurrentCanvas, ox, row + oy);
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
            d += skip;
            col += skip;
        }
        if (opaque) {
            for (k = n; k != 0; k--) {
                *d++ = lut[*run++];
                col++;
            }
        } else {
            col += n;
            d += n;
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
            fn_802C5024(x, y, '#', color);
        } else {
            fn_802C5024(x, y, ch, color);
        }
        x += 8;
    }
}

int GetDebugTextWidth(const char* str) { return strlen(str) * 8; }

int fn_802C501C(void) { return 8; }

void fn_802C5024(int x, int y, int ch, u32 color) {}

}  // extern "C"
