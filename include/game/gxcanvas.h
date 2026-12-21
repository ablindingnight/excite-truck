#ifndef GAME_GXCANVAS_H
#define GAME_GXCANVAS_H
#include "types.h"
struct gxClipRect {
    s32 left, top, right, bottom;
};

// Existing software canvas record; field names are reconstructed. The provider stores the new current canvas and returns the previous one.
struct gxCanvas {
    s8 fmt;     // offset 0x0
    u8 flags;   // offset 0x1
    void* data; // offset 0x4
    s32 w;      // offset 0x8
    s32 h;      // offset 0xC
    s32 stride; // offset 0x10
    gxClipRect bounds;  // offset 0x14
};
// Sprite stamps are owned by gxcanvas.cpp.
struct gxStamp;

// The canvas format that SetCanvasSize uses; SetVideoMode writes it. The game's object is 8 bytes (the first is the format,
// the rest read 0 and nothing else touches them), which puts the "canvas" string where the game has it.
struct CanvasDefault {
    s8 fmt;      // offset 0x0
    s8 rest[7];  // offset 0x1
};

extern "C" {
gxCanvas* gxCanvasGet(const char* name);
gxCanvas* SetCurrentCanvas(gxCanvas* c);
void gxPoint(int x, int y, u32 color);
void FillCanvasRect(int x0, int y0, int x1, int y1, u32 color);
void BlitCanvasToScreen(gxCanvas* src, int x, int y);
void DrawCanvasRegion(gxCanvas* src, int x, int y);
void DrawCanvasLine(int x0, int y0, int x1, int y1, u32 color);
gxStamp* LoadStampWithVersionCheck(const char* name);
void FreeStamp(gxStamp* st);
void DrawStampFrame(gxStamp* st, int x, int y, int frame, u16* pal);
s32 GetStampWidth(gxStamp* st);
s32 GetStampHeight(gxStamp* st);
s32 GetStampFrameCount(gxStamp* st);
void GetStampOffset(gxStamp* st, s32* ox, s32* oy);
void DrawCanvasText(int x, int y, const char* str, u32 color);
int GetDebugTextWidth(const char* str);
int GetDebugTextHeight(void);
void ReleaseCanvas(gxCanvas* c);
// Software canvas colors (defined in gxcanvas.cpp).
extern const u32 gColorBlack;  // debug text shadow color (fonttext)
extern const u32 gColorWhite;  // debug text color (fonttext)
extern const u32 gColorGray;
extern const u32 gColorDarkGray;
}

extern CanvasDefault gCanvasDefaultFormat;

#endif
