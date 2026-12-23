// UI text overlay: screen-space text and rectangles in pixel coordinates,
// drawn through the SWF text path when available, else with the uifnt bitmap font. Names are guesses.
// Talks to: gtext, mrender, res, uidraw.
#include "game/vidsetup.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/gtext.h"
#include "game/uidraw.h"
#include "game/res.h"
#include "game/uitext.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include <stdarg.h>

extern "C" {

}



GTextFont* gUiFont;  // font
u8 gUITextDrawing;
u8 gUITextInitialized;

extern "C" {

// Draws text at pixel (x, y), counted from the top left, at scale 0.4: queued through the text buffer when there is
// one and the text is under 63 characters, otherwise drawn directly with the font.
void DrawUIOverlayText(int x, int y, const char* text, u32 color, int flags) {
    if (HasTextBuffer() && strlen(text) + 1 < 64) {
        QueueText(text, color, flags, 0, x - gScreenWidth / 2, gScreenHeight / 2 - y, 0.4f);
    } else {
        DrawColoredText(text, gUiFont, x - gScreenWidth / 2, gScreenHeight / 2 - y, color, flags, 0.4f, 0.0f, 1.0f);
    }
}

// Loads uifnt.gtx, or uifnt_o.gtx when that does not exist.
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

// Sets up pixel drawing: a projection of 82.5 degrees (near 1, far 1000) with the camera at z = -(screen width / 2) /
// projection scale.
void BeginUIText(void) {
    ValMatrix cam;
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
    ResetTransformMatrix(&cam);
    cam.pos.z = -(gScreenWidth / 2) / gProjectionScale;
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

// The font height at the 0.4 scale.
int GetUITextHeight(void) { return 0.4f * GetGTextFontHeight(gUiFont); }

// Draws text 3 pixels above y with flags 9.
void DrawUIText(int x, int y, const char* text, u32 color) { DrawUIOverlayText(x, y - 3, text, color, 9); }

void DrawUITextF(int x, int y, u32 color, const char* fmt, ...) {
    char buf[0x100];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    DrawUIText(x, y, buf, color);
}

// Fills a rectangle given in pixels from the top left.
void DrawUIRect(int x0, int y0, int x1, int y1, u32 color) {
    BeginTexturedDrawWorld(-1);
    DrawFilledRect(x0 - gScreenWidth / 2, gScreenHeight / 2 - y0, x1 - gScreenWidth / 2, gScreenHeight / 2 - y1,
                color);
    EndTexturedDraw();
}

}  // extern "C"
