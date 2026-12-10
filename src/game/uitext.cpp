// UI text overlay (0x8023875C-0x80238BF4): screen-space text and rectangles in pixel coordinates,
// drawn through the SWF text path when available, else with the uifnt bitmap font. Names are guesses.
// Talks to: gtext, mrender, res, uidraw.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include <stdarg.h>

// Camera: common.h's PlainValMatrix.
extern "C" {
size_t strlen(const char* s);
int vsprintf(char* buf, const char* fmt, va_list args);
int ResourceExists(const char* name);
int HasTextBuffer(void);
void SetGTextDrawing(int on);
void QueueText(const char* text, u32 color, int flags, int unk, f32 x, f32 y, f32 scale);
void RenderTextWithOutline(void);
void DrawColoredText(const char* text, int font, f32 x, f32 y, u32 color, int flags, f32 scale, f32 z, f32 alpha);
s32 gTextGetFont(const char* name);  // load font
void ReleaseGTextFont(s32 font);
int GetGTextFontHeight(int font);
void ResetTransformMatrix(PlainValMatrix* cam);
void SetRenderCamera(PlainValMatrix* cam);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void BeginTexturedDrawWorld(s32 tex);
void DrawFilledRect(int x0, int y0, int x1, int y1, u32 color);
void EndTexturedDraw(void);
}

extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height
extern f32 gProjectionScale;

s32 gUiFont;  // font
u8 gUITextDrawing;
u8 gUITextInitialized;

extern "C" {

void DrawUIOverlayText(int x, int y, const char* text, u32 color, int flags) {
    if (HasTextBuffer() && strlen(text) + 1 < 64) {
        QueueText(text, color, flags, 0, x - gScreenWidth / 2, gScreenHeight / 2 - y, 0.4f);
    } else {
        DrawColoredText(text, gUiFont, x - gScreenWidth / 2, gScreenHeight / 2 - y, color, flags, 0.4f, 0.0f, 1.0f);
    }
}

void LoadUiFont(void) {
    gUITextInitialized = 1;
    const char* names[2] = {"uifnt.gtx", "uifnt_o.gtx"};
    for (u32 i = 0; i < 2; i++) {
        if (ResourceExists(names[i])) {
            gUiFont = gTextGetFont(names[i]);
            break;
        }
    }
}

void FreeUIText(void) {
    gUITextInitialized = 0;
    if (gUiFont) {
        ReleaseGTextFont(gUiFont);
    }
    gUiFont = 0;
}

void BeginUIText(void) {
    PlainValMatrix cam;
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
    ResetTransformMatrix(&cam);
    cam.origin.z = -(gScreenWidth / 2) / gProjectionScale;
    SetRenderCamera(&cam);
    gUITextDrawing = 1;
    SetGTextDrawing(1);
}

void EndUITextDraw(void) {
    if (HasTextBuffer()) {
        RenderTextWithOutline();
    }
    gUITextDrawing = 0;
    SetGTextDrawing(0);
}

int GetUITextHeight(void) { return 0.4f * GetGTextFontHeight(gUiFont); }

void fn_80238A74(int x, int y, const char* text, u32 color) { DrawUIOverlayText(x, y - 3, text, color, 9); }

void DrawUITextF(int x, int y, u32 color, const char* fmt, ...) {
    char buf[0x100];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    fn_80238A74(x, y, buf, color);
}

void DrawUIRect(int x0, int y0, int x1, int y1, u32 color) {
    BeginTexturedDrawWorld(-1);
    DrawFilledRect(x0 - gScreenWidth / 2, gScreenHeight / 2 - y0, x1 - gScreenWidth / 2, gScreenHeight / 2 - y1,
                color);
    EndTexturedDraw();
}

}  // extern "C"
