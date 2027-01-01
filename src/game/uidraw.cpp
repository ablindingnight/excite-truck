// Draws menu panels and loading bars, animates the selection glow and formats stunt scores with commas.
// Application startup prepares the shared drawing space, fonts, backgrounds and animation. Shutdown
// releases them. Layouts measure positions right and down from the top left. Drawing measures
// right and up from the centre. Solid and textured rectangles use the current placement and opacity.
// The selection can pulse in the active window. Other windows stay steady with no glow.
// Moving the menu cursor can restart the pulse. The gold glow then grows and fades over half a second.
// The pulse repeats every two seconds. The glow stays invisible through those cycles until the menu
// restarts the pulse, for example when the player switches between Yes and No.
// Menus can use the game clock. The pause screen uses real time.
// Dashboard margins start at 15 layout units on each side, 24 above and 4 below. Widescreen
// moves both side margins outward. In Versus the two views have no margin at their shared edge.
// All menu strips drawn as scrolling rectangles have zero speed, so they stay in place.
// Unused: three text styles would wrap moving text across opposite screen edges.
// No US layout selects those styles.
// Talks to: app, uictx, gtext, gart, gback, mrender, widgets, widgetwin, dashhelper, stunts, gtime.
#include "game/common.h"
#include "game/mrender.h"
#include "game/gtime.h"
#include "game/vidsetup.h"
#include "game/kernel.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/menu.h"
#include "game/gart.h"
#include "game/gtext.h"
#include "game/uidraw.h"
#include <math.h>
#include "game/gback.h"

#include "game/uicontext.h"


#include "game/uivertex.h"
#include "game/mathutil.h"
#include "game/clamp01.h"
#include "game/round.h"
#include "game/random.h"
#include "game/uianime.h"

u8 gUIStrippedOverlayEnabled;  // never set in the shipped game
UIContext* gRootUIContext;  // the root UI context
f32 gUIPulsePhase;         // pulse phase offset
f32 gUIPulseStartTime;         // pulse start time
u8 gUIPulseEnabled = 1;      // pulsing enabled

void WrapPairToRange(f32* a, f32* b, f32 lo, f32 hi, f32 range);

// Starts the menu UI: seeds the random generator, creates the root UI context (identity transform) and sets up
// fonts, backgrounds, art, the clock and animations.
void InitializeUIDrawingContext(void) {
    ResetRandomGenerator(2);
    UIContextBegin();
    ValMatrix xf;
    xf.rot.Identity();
    xf.pos.x = 0.0f;
    xf.pos.y = 0.0f;
    xf.pos.z = 0.0f;
    gRootUIContext = CreateUIContext(&xf);
    AppendNodeToUIList(gRootUIContext);
    gTextBegin();
    InitializeBackgroundSystem();
    gArtStartCheck();
    ResetGTime();
    InitUiAnime();
}

// Undoes InitializeUIDrawingContext, mostly in reverse order.
void CleanupUIResources(void) {
    PopUIContext();
    delete gRootUIContext;
    ResetUiAnime();
    HandleArtCleanup();
    DeallocateBackgrounds();
    FreeFontTracker();
    UIContextEnd();
}

// Draws a colored rectangle scrolling by t * speed. Flags: 1 scrolls in y, 2 in x, 4 in z, 8 widens the wrap bounds
// by margin, and 8 or 16 wraps the rectangle around the 640x480 screen. The screen is centered on the origin.
void DrawScrollingRect(f32 x, u32 color, int flags, f32 y, f32 z, f32 w, f32 h, f32 speed, f32 t, f32 margin) {
    f32 x0 = x;
    f32 y0 = y;
    f32 x1 = x0 + w;
    f32 y1 = y0 + h;
    // Scroll the rectangle along Y (bit 0), X (bit 1), or Z (bit 2) by t * speed.
    if (flags & 1) {
        y0 = y + t * speed;
        y1 = y0 + h;
    }
    if (flags & 2) {
        x0 = x + t * speed;
        x1 = x0 + w;
    }
    if (flags & 4) {
        z += t * speed;
    }
    f32 l = -320.0f;
    f32 r = 320.0f;
    f32 b = -240.0f;
    f32 tp = 240.0f;
    BeginTexturedDrawWithMatrix(-1, &GetTopUIContext()->xf);
    color = ApplyTopUIAlpha(color);
    if (flags & 8) {
        l -= margin;
        r += margin;
        b -= margin;
        tp += margin;
    }
    // When wrap flags (8 or 16) are set, wrap bounds and draw the overflow quad before the primary quad.
    if ((flags & 8) || (flags & 16)) {
        WrapPairToRange(&x0, &x1, l, r, -l + r);
        WrapPairToRange(&y0, &y1, b, tp, -b + tp);
        f32 wx0 = -1.0f;
        f32 wx1 = wx0;
        f32 wy0 = wx0;
        f32 wy1 = wx0;
        if (x0 < l) {
            wy0 = y0;
            wx1 = r;
            wy1 = y1;
            wx0 = x0 + (-l + r);
        }
        if (x1 > r) {
            wy0 = y0;
            wx0 = l;
            wy1 = y1;
            wx1 = x1 - (-l + r);
        }
        if (y0 < b) {
            wy1 = tp;
            wy0 = y0 + (-b + tp);
            if (wx0 == -1.0f) {
                wx0 = x0;
                wx1 = x1;
            }
        }
        if (y1 > tp) {
            wy0 = b;
            wy1 = y1 - (-b + tp);
            if (wx0 == -1.0f) {
                wx0 = x0;
                wx1 = x1;
            }
        }
        TVtx v[4] ALIGN(16);
        SetUIVertex(&v[0], color, wx0, wy0, z, 0.0f, 0.0f);
        SetUIVertex(&v[1], color, wx1, wy0, z, 1.0f, 0.0f);
        SetUIVertex(&v[2], color, wx0, wy1, z, 0.0f, 1.0f);
        SetUIVertex(&v[3], color, wx1, wy1, z, 1.0f, 1.0f);
        u16 idx[6] = {0, 3, 1, 0, 2, 3};
        mrDrawIndexedColorTriangles(v, 4, idx, 6);  // four vertices supplied
    }
    TVtx v[4] ALIGN(16);
    SetUIVertex(&v[0], color, x0, y0, z, 0.0f, 0.0f);
    SetUIVertex(&v[1], color, x1, y0, z, 1.0f, 0.0f);
    SetUIVertex(&v[2], color, x0, y1, z, 0.0f, 1.0f);
    SetUIVertex(&v[3], color, x1, y1, z, 1.0f, 1.0f);
    u16 idx[6] = {0, 3, 1, 0, 2, 3};
    mrDrawIndexedColorTriangles(v, 4, idx, 6);
    EndTexturedDraw();
}

// Unused: would move text sideways. When the text crosses the left or right edge plus the extra
// margin, a second copy would appear at the opposite edge.
void DrawTextScrollingX(const char* text, GTextFont* font, f32 x, f32 y, f32 a, f32 scale, u32 color, int align,
                 f32 speed, f32 t, f32 margin) {
    f32 width = CalculateTextWidth(font, text, 1.0f);
    f32 x0 = x + t * speed;
    width = scale * width;
    f32 l = -320.0f - margin;
    f32 r = 320.0f + margin;
    f32 x1 = x0 + width;
    WrapPairToRange(&x0, &x1, l, r, -l + r);
    int wrap = 0;
    f32 wx = -320.0f;
    if (x0 < l) {
        wrap = 1;
        wx = x0 + (-l + r);
    }
    if (x1 > r) {
        wrap = 1;
        wx = (x1 - (-l + r)) - width;
    }
    if (wrap) {
        DrawColoredText(text, font, wx, y, color, align, scale, a, 1.0f);
    }
    DrawColoredText(text, font, x0, y, color, align, scale, a, 1.0f);
}

// Unused: would scroll vertical text using its scaled width. The wrap boundaries would sit 244 layout
// units plus the margin above and below the centre.
void DrawMarqueeText(const char* text, GTextFont* font, f32 x, f32 y, f32 a, f32 scale, u32 color, int align,
                 f32 speed, f32 t, f32 margin) {
    f32 width = CalculateTextWidth(font, text, 1.0f);
    f32 y0 = y + t * speed;
    width = scale * width;
    f32 l = -244.0f - margin;
    f32 r = 244.0f + margin;
    f32 y1 = y0 - width;
    WrapPairToRange(&y1, &y0, l, r, -l + r);
    int wrap = 0;
    f32 wy = -244.0f;
    if (y1 < l) {
        wrap = 1;
        f32 w0 = y1 + (-l + r);
        wy = w0 + width;
    }
    if (y0 > r) {
        wrap = 1;
        wy = y0 - (-l + r);
    }
    if (wrap) {
        DrawVerticalText(text, font, color, align, x, wy, scale, a);
    }
    DrawVerticalText(text, font, color, align, x, y0, scale, a);
}

// Unused: would move a line of text up or down and use its scaled font height to decide when to wrap.
// The distance between wrap boundaries would be 480 layout units plus the top and bottom margins.
void DrawTextScrollingY(const char* text, GTextFont* font, f32 x, f32 y, f32 a, f32 scale, u32 color, int align,
                 f32 speed, f32 t, f32 margin) {
    int fontHeight = GetGTextFontHeight(font);
    f32 y0 = y + t * speed;
    f32 height = scale * fontHeight;
    f32 l = -240.0f - margin;
    f32 r = 240.0f + margin;
    f32 y1 = y0 - height;
    WrapPairToRange(&y1, &y0, l, r, -l + r);
    int wrap = 0;
    f32 wy = -240.0f;
    if (y1 < l) {
        wrap = 1;
        f32 w0 = y1 + (-l + r);
        wy = w0 + height;
    }
    if (y0 > r) {
        wrap = 1;
        wy = y0 - (-l + r);
    }
    if (wrap) {
        DrawColoredText(text, font, x, wy, color, align, scale, a, 1.0f);
    }
    DrawColoredText(text, font, x, y0, color, align, scale, a, 1.0f);
}

// Fills an untextured rectangle, with the top context's alpha applied to the color.
void DrawColoredQuad(u32 color, f32 x0, f32 y0, f32 x1, f32 y1, f32 z) {
    BeginTexturedDrawWithMatrix(-1, &GetTopUIContext()->xf);
    u32 draw_color = ApplyTopUIAlpha(color);
    TVtx vertices[4] ALIGN(16);
    SetUIVertex(&vertices[0], draw_color, x0, y0, z, 0.0f, 0.0f);
    SetUIVertex(&vertices[1], draw_color, x1, y0, z, 0.0f, 0.0f);
    SetUIVertex(&vertices[2], draw_color, x0, y1, z, 0.0f, 0.0f);
    SetUIVertex(&vertices[3], draw_color, x1, y1, z, 0.0f, 0.0f);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
    EndTexturedDraw();
}

// A vertex at (x, y, z) with the colour and the texture coordinates (u, v).
TVtx CreateUIVertex(u32 color, f32 x, f32 y, f32 z, f32 u, f32 v) {
    TVtx r;
    r.pos.x = x;
    r.pos.y = y;
    r.pos.z = z;
    r.color = color;
    r.u = u;
    r.v = v;
    return r;
}

// Splits an ARGB colour into its four bytes.
void ExtractColorComponents(u32 c, u8* a, u8* r, u8* g, u8* b) {
    *a = c >> 24;
    *r = c >> 16;
    *g = c >> 8;
    *b = c;
}

// Starts a render frame for a loading screen: full viewport, cleared screen, given camera, 82.5 degree projection.
void BeginUIFrame(const ValMatrix* camera_frame) {
    SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
    ClearRenderScreen(3);
    BeginRenderFrame();
    SetRenderCamera(camera_frame);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
}

// Finishes the render frame before finishing the video frame.
void FinishUIFrame(void) {
    FinishRenderFrame();
    FinishVideoFrame();
}

// Stripped from ET; only its constant remains.
f32 UIDrawStrippedPeriod(void) { return 2.0f; }

// Identity rotation with position z set to -365.
void ResetTransformMatrix(ValMatrix* xform) {
    xform->rot.x.x = 1.0f;
    xform->rot.y.x = 0.0f;
    xform->rot.x.z = 0.0f;
    xform->rot.x.y = 0.0f;
    xform->rot.y.y = 1.0f;
    xform->rot.z.y = 0.0f;
    xform->rot.z.x = 0.0f;
    xform->rot.y.z = 0.0f;
    xform->rot.z.z = 1.0f;
    xform->pos.x = 0.0f;
    xform->pos.y = 0.0f;
    xform->pos.z = -365.0f;
}


// Scales the color's alpha by the alpha of the current top UI context.
u32 ApplyTopUIAlpha(u32 color) {
    u8 a = 0;
    u8 r = 0;
    u8 g = 0;
    u8 b = 0;
    ExtractColorComponents(color, &a, &r, &g, &b);
    f32 k = GetTopUIContext()->alpha;
    return ARGB((int)(a * k), r, g, b);
}

// Converts a layout position (origin at the top left) to screen coordinates (origin at the center, y up).
void CalculateScreenPosition(f32* x, f32* y, int lx, int ly) {
    *x = lx - gLayoutWidth / 2;
    *y = gLayoutHeight / 2 - ly;
}

// When both ends lie beyond the same edge of lo..hi, shifts both by whole multiples of range to bring them back.
void WrapPairToRange(f32* a, f32* b, f32 lo, f32 hi, f32 range) {
    f32 x0 = *a;
    f32 x1 = *b;
    if (x0 < lo && x1 < lo) {
        f32 m = MaxF(x0, x1);
        int n = (int)((lo - m) / range) + 1;
        x0 += n * range;
        x1 += n * range;
    } else if (x0 > hi && x1 > hi) {
        f32 m = MinF(x0, x1);
        int n = (int)((m - hi) / range) + 1;
        x0 -= n * range;
        x1 -= n * range;
    }
    *a = x0;
    *b = x1;
}

// Stripped from ET; only its constant remains.
f32 UIDrawStrippedRamp(void) { return 0.25f; }

// Unused: both callers test gUIStrippedOverlayEnabled, which is never set. Does nothing.
void UIDrawStrippedOverlay(void) {}

// Restarts the shared UI pulse at time t, so the pulse cycle begins from this moment.
void SetUIPulsePhase(f32 t, f32 period) {
    gUIPulseStartTime = t;
    gUIPulsePhase = fmod(t, period);
    if (gUIPulsePhase < 0.0f) {
        gUIPulsePhase += period;
    }
    gUIPulsePhase = period - gUIPulsePhase;
}

// A wave of the given period that swings between 0.5 and 1, with the pulse phase added to the time.
f32 GetUIPulseWave(f32 t, f32 period) {
    f32 m = fmod(t + gUIPulsePhase, period);
    if (m < 0.0f) {
        m += period;
    }
    m /= period;
    if (m < 0.5f) {
        m = 1.0f - m;
    }
    return m;
}

// The pulse value: rises from 0 to 0.5 over half a period after the pulse start, then follows GetUIPulseWave (the
// period is at least 0.01).
f32 GetUIPulseAt(f32 now, f32 period) {
    period = MaxF(period, 0.01f);
    f32 t = (now - gUIPulseStartTime) / period;
    if (t < 0.5f) {
        return t;
    }
    return GetUIPulseWave(now, period);
}

// Restarts the pulse with a 2 second period, timed by the real clock (real == 1) or the game clock.
void UpdateUIPulse(int real) {
    if (real == 1) {
        SetUIPulsePhase(GetMilliseconds() / 1000.0f, 2.0f);
    } else {
        SetUIPulsePhase(GetElapsedSeconds(), 2.0f);
    }
}

// Current value of the shared UI pulse (period 2 s); 1 when pulsing is switched off.
f32 GetUIPulse(int real) {
    if (!gUIPulseEnabled) {
        return 1.0f;
    }
    if (real == 1) {
        return GetUIPulseAt(GetMilliseconds() / 1000.0f, 2.0f);
    }
    return GetUIPulseAt(GetElapsedSeconds(), 2.0f);
}

// Gives the menu highlight color 0xFFFFCA44; GetUIPulseGlow and LevelNode::Draw (challenge path) use it.
void GetUIHighlightColor(u32* color) { *color = 0xFFFFCA44; }


// Glow for a highlighted item: as the pulse goes from 0 to 0.25 the alpha fades from 255 to 0 and the growth rises
// from 0 to 0.4. The color is the highlight color.
void GetUIPulseGlow(u8* alpha, f32* grow, u32* color, int real) {
    f32 p = GetUIPulse(real);
    int a = (int)LerpRange(0.0f, 0.25f, 255.0f, 0.0f, p);
    *alpha = ClampByte(a);
    *grow = LerpRange(0.0f, 0.25f, 0.0f, 0.4f, p);
    GetUIHighlightColor(color);
}

// Sets gUIPulseEnabled (off makes GetUIPulse 1); RenderWidgetWindows clears it for inactive windows, then sets it.
void SetUIPulseEnabled(int on) { gUIPulseEnabled = on; }


// Screen margins for the UI. Percentage margins are computed first but then replaced by fixed
// values (15 left and right, 24 top, 4 bottom); letterbox and widescreen reduce left and right for the wider screen.
void CalculateScreenMargins(int* top, int* bottom, int* left, int* right) {
    f32 k = UseNarrowScreenMargins() ? 0.9f : 0.85f;
    f32 inv = 1.0f - k;
    int mx = (int)(0.5f + 0.5f * (640.0f * inv));
    int my = (int)(0.5f + 0.5f * (480.0f * inv));
    *left = mx;
    *right = mx;
    *top = my;
    *bottom = my;
    *left = 15;
    *right = 15;
    *top = 24;
    *bottom = 4;
    if (IsLetterbox() || IsWidescreen()) {
        *left -= Round(0.5f * (640.0f * (1.0f / gWidescreenScale - 1.0f)));
        *right -= Round(0.5f * (640.0f * (1.0f / gWidescreenScale - 1.0f)));
    }
}

// Draws texture tex over a rectangle with its top left at (x, y), mapping u0..u1 and v0..v1, tinted by color.
void DrawTexturedQuad(f32 x, f32 y, f32 w, f32 h, s32 tex, f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    BeginTexturedDrawWithMatrix(tex, &GetTopUIContext()->xf);
    u32 draw_color = ApplyTopUIAlpha(color);
    f32 z = 0.0f;
    TVtx vertices[4] ALIGN(16);
    SetUIVertex(&vertices[0], draw_color, x, y, z, u0, v0);
    SetUIVertex(&vertices[1], draw_color, x + w, y, z, u1, v0);
    SetUIVertex(&vertices[2], draw_color, x, y - h, z, u0, v1);
    SetUIVertex(&vertices[3], draw_color, x + w, y - h, z, u1, v1);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
    EndTexturedDraw();
}

// Sets a vertex's position, colour and texture coordinates (u, v).
void SetUIVertex(TVtx* vertex, u32 color, f32 x, f32 y, f32 z, f32 u, f32 v) {
    vertex->pos.x = x;
    vertex->pos.y = y;
    vertex->pos.z = z;
    vertex->color = color;
    vertex->u = u;
    vertex->v = v;
}

// Writes value as decimal digits with a comma every three digits, filling the buffer from the end. Values too big for
// size are clamped to a size-dependent maximum, worked out in 32 bits: from size 15 up the power of ten wraps, so the
// 16-byte buffers of stunts cap at 1215752191. Returns where the text starts inside buf.
char* FormatNumberWithCommas(char* buf, int size, u32 value) {
    int n = size - 1;
    int digits = n - (n - 1) / 3;
    u32 max = 1;
    for (int i = 0; i < digits; i++) {
        max *= 10;
    }
    value = MIN(value, max - 1);
    char* write_ptr = buf + size;
    *--write_ptr = 0;
    int group = 4;
    --write_ptr;
    do {
        if (--group == 0) {
            *write_ptr-- = ',';
            group = 3;
        }
        *write_ptr-- = '0' + value % 10;
        value /= 10;
    } while (value);
    return write_ptr + 1;
}
