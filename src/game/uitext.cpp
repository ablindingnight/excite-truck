// Loads a font for debug overlays when the menus or a race start and releases it when they end.
// The game looks for uifnt.gtx first and tries uifnt_o.gtx if the first is absent.
// Unused: the overlays would put text and coloured rectangles on the screen. The game never
// opens the sound and detail debug screens, the interlude editor or the animation viewer.
// Talks to: uiapi, gameloop, gtext, mrender, res, uidraw.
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




GTextFont* gUiFont;  // font
u8 gUITextDrawing;
u8 gUITextInitialized;

// Unused: would draw text at 40 percent of normal size, with positions measured in pixels from
// the top left of the screen. A queue would hold messages of up to 62 bytes and use its own font.
// Before accepting a new message, a full queue would draw all 96 waiting messages.
// Longer messages, or any text without a queue, would draw immediately with the overlay font.
void DrawUIOverlayText(int x, int y, const char* text, u32 color, int flags) {
    if (HasTextBuffer() && strlen(text) + 1 < 64) {
        QueueText(text, color, flags, 0, x - gScreenWidth / 2, gScreenHeight / 2 - y, 0.4f);
    } else {
        DrawColoredText(text, gUiFont, x - gScreenWidth / 2, gScreenHeight / 2 - y, color, flags, 0.4f, 0.0f, 1.0f);
    }
}

// Requests uifnt.gtx if present, otherwise uifnt_o.gtx if available.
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

// Releases the font if loaded and clears the choice.
void FreeUIText(void) {
    gUITextInitialized = 0;
    if (gUiFont) {
        ReleaseGTextFont(gUiFont);
    }
    gUiFont = 0;
}

// Unused: would set up a camera with an 82.5 degree view for drawing in screen pixels.
// The near and far planes would be 1 and 1000 units from the camera. To place the camera on the
// negative Z axis, the game would divide half the screen width by the projection scale and use
// that distance from the origin.
void BeginUIText(void) {
    ValMatrix cam;
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
    ResetTransformMatrix(&cam);
    cam.pos.z = -(gScreenWidth / 2) / gProjectionScale;
    SetRenderCamera(&cam);
    gUITextDrawing = 1;
    SetGTextDrawing(1);
}

// Unused: would draw the waiting messages if a queue existed, then end both overlay and font drawing.
void EndUITextDraw(void) {
    if (HasTextBuffer()) {
        FlushIngameText();
    }
    gUITextDrawing = 0;
    SetGTextDrawing(0);
}

// Unused: would give the font height in whole pixels at 40 percent size.
int GetUITextHeight(void) { return 0.4f * GetGTextFontHeight(gUiFont); }

// Unused: would place the top left of the text three pixels above the requested point.
void DrawUIText(int x, int y, const char* text, u32 color) { DrawUIOverlayText(x, y - 3, text, color, 9); }

// Unused: would format the text before sending it for display, using 256 bytes without checking the length.
void DrawUITextF(int x, int y, u32 color, const char* fmt, ...) {
    char buf[0x100];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    DrawUIText(x, y, buf, color);
}

// Unused: would fill a rectangle between two corners measured in pixels from the top left.
void DrawUIRect(int x0, int y0, int x1, int y1, u32 color) {
    BeginTexturedDrawWorld(-1);
    DrawFilledRect(x0 - gScreenWidth / 2, gScreenHeight / 2 - y0, x1 - gScreenWidth / 2, gScreenHeight / 2 - y1,
                color);
    EndTexturedDraw();
}
