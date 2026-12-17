#ifndef GAME_GXCANVAS_H
#define GAME_GXCANVAS_H
#include "types.h"
// Existing software canvas record; field names are reconstructed. The provider stores the new current canvas and returns the previous one.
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
extern "C" gxCanvas* SetCurrentCanvas(gxCanvas* c);
// Sprite stamps are owned by gxcanvas.cpp.
struct gxStamp;
extern "C" {
gxStamp* LoadStampWithVersionCheck(const char* name);
void FreeStamp(gxStamp* st);
void DrawStampFrame(gxStamp* st, int x, int y, int frame, u16* pal);
s32 GetStampWidth(gxStamp* st);
s32 GetStampHeight(gxStamp* st);
s32 GetStampFrameCount(gxStamp* st);
void GetStampOffset(gxStamp* st, s32* ox, s32* oy);
}

// The canvas format that SetCanvasSize uses; SetVideoMode writes it. 8-aligned type: retail .sdata keeps the "canvas"
// literal at +8, after 7 zero bytes (user-approved layout 2026-12-01; the struct form itself is unproven).
struct CanvasDefault {
    s8 fmt;     // offset 0x0
} __attribute__((aligned(8)));
extern CanvasDefault gCanvasDefaultFormat;

// Software canvas colors (defined in gxcanvas.cpp).
extern "C" {
extern const u32 gColorBlack;  // debug text shadow color (fonttext)
extern const u32 gColorWhite;  // debug text color (fonttext)
extern const u32 gColorGray;
extern const u32 gColorDarkGray;
}

#ifdef __cplusplus
extern "C" {
#endif
void DrawCanvasText(int x, int y, const char* str, u32 color);
void FillCanvasRect(int x0, int y0, int x1, int y1, u32 color);
void DrawCanvasLine(int x0, int y0, int x1, int y1, u32 color);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void BlitCanvasToScreen(gxCanvas* src, int x, int y);
void DrawCanvasRegion(gxCanvas* src, int x, int y);
gxCanvas* gxCanvasGet(const char* name);
void gxPoint(int x, int y, u32 color);
#ifdef __cplusplus
}
#endif

#endif
