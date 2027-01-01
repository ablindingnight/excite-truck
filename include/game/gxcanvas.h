#ifndef GAME_GXCANVAS_H
#define GAME_GXCANVAS_H
// gxCanvas describes a software pixel buffer. gxClipRect holds its clipping bounds.
// gxcanvas.cpp draws and copies pixels, decodes stamp runs and draws debug text.
#include "types.h"
// Debug text reserves eight pixels per byte but draws no letters.
// The four edges of a canvas's drawing area, saved and restored around each temporary
// horizontal or vertical narrowing of that area.
struct gxClipRect {
    // right is exclusive. A blit starting there is rejected and one crossing it loses width.
    // bottom is exclusive. ResetCanvasClip sets it to h, and the stamp stops before that row.
    // left is inclusive. Clipping a blit here advances the source X by the amount cut from the destination.
    // top is inclusive. Clipping a blit here advances the source Y and shortens its height.
    s32 left, top, right, bottom;
};

// A software canvas: pixel format, flags, pixels, size, row stride and clip rectangle (0x24 bytes; a "CANV" resource is
// this header, then its pixels).
struct gxCanvas {
    s8 fmt;     // offset 0x0: pixel format, 1 ARGB4444, 3 RGB555, 4 RGB565, 5 ARGB8888
    // Flags: 0x82 from InitializeCanvasBuffer, 0x80 for the ROM-font canvas and both CANV files; flag 0x4 marks the
    // display canvas (drawing skips it), and nothing sets it.
    u8 flags;   // offset 0x1
    void* data; // offset 0x4: the pixels
    // Width in pixels (InitializeCanvasBuffer, or the file's, swapped on load); clipping and copies use it.
    s32 w;      // offset 0x8
    // Height in pixels (InitializeCanvasBuffer, or the file's, swapped on load); clipping, copies and frames use it.
    s32 h;      // offset 0xC
    s32 stride; // offset 0x10: bytes per row
    gxClipRect bounds;  // offset 0x14: the clip rectangle drawing stays inside
};
// Sprite stamps are owned by gxcanvas.cpp.
struct gxStamp;

// SetVideoMode writes the canvas format that SetCanvasSize uses. Only the first byte of the eight is used.
// The remaining seven zero bytes keep the following "canvas" string at its original address.
struct CanvasDefault {
    // Starts at 3. Video mode 2 supplies format 4 for the window's initial 4 by 4 canvas.
    s8 fmt;      // offset 0x0
    // Seven zero bytes, never read; they keep the "canvas" string after them at its original address.
    s8 rest[7];  // offset 0x1
};

gxCanvas* gxCanvasGet(const char* name);
gxCanvas* SetCurrentCanvas(gxCanvas* c);
void gxPoint(int x, int y, u32 color);
void FillCanvasRect(int x0, int y0, int x1, int y1, u32 color);
void CopyCanvasToCurrent(gxCanvas* src, int x, int y);
void AlphaBlitCanvasToCurrent(gxCanvas* src, int x, int y);
void DrawCanvasLine(int x0, int y0, int x1, int y1, u32 color);
gxStamp* LoadStampWithVersionCheck(const char* name);
void FreeStamp(gxStamp* st);
void DrawStampFrame(gxStamp* st, int x, int y, int frame, u16* pal);
s32 GetStampWidth(gxStamp* st);
s32 GetStampHeight(gxStamp* st);
s32 GetStampFrameCount(gxStamp* st);
void GetStampOffset(gxStamp* st, s32* ox, s32* oy);
void DrawDebugText(int x, int y, const char* str, u32 color);
int GetDebugTextWidth(const char* str);
int GetDebugTextHeight(void);
void ReleaseCanvas(gxCanvas* c);
// Software canvas colors (defined in gxcanvas.cpp).
extern const u32 gColorBlack;  // debug text shadow color (fonttext)
extern const u32 gColorWhite;  // debug text color (fonttext)
extern const u32 gColorGray;
extern const u32 gColorDarkGray;
void ResetCanvasClip(gxCanvas*);
void SetCanvasClip(gxCanvas*, int, int, int, int);
void SetCanvasSize(gxCanvas* canvas, int w, int h);
void FreeCanvasPixels(gxCanvas* canvas);
extern const u32 gColorYellow;
extern const u32 gColorBlue;

extern CanvasDefault gCanvasDefaultFormat;

#endif
