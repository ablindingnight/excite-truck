// UI drawing helpers (0x80230090-0x80231504): UI start-up and shut-down, screen-wrapped rectangles and
// text, filled and textured quads, colour fading by the current UI context, the shared pulse/flash
// timer, TV safe-area margins and number formatting with thousands separators. Names are guesses.
#include "game/common.h"
#include "game/gart.h"
#include "game/gtext.h"
#include "game/uidraw.h"
#include <math.h>

#include "game/uicontext.h"


#include "game/uivertex.h"
#include "game/mathutil.h"
#include "game/clamp01.h"
#include "game/round.h"

void UIContextBegin(void);
void UIContextEnd(void);

extern "C" {
void ResetRandomGenerator(int a);
UIContext* CreateUIContext(const UIXform* xf, f32 alpha = 1.0f);



void InitializeFontSystem(void);
void FreeFontTracker(void);
void InitializeBackgroundSystem(void);
void DeallocateBackgrounds(void);
void ResetGTime(void);
void InitUiAnime(void);
void fn_80236774(void);




void BeginTexturedDrawWithMatrix(s32 tex, const void* m);
void fn_802C8DB8(UIVertex* v, int nv, const u16* idx, int ni);
void EndTexturedDraw(void);
void SetRenderViewport(int x, int y, int w, int h);
void ClearRenderScreen(int a);
void BeginRenderFrame(void);
void SetRenderCamera(const void* m);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void FinishRenderFrame(void);
void FinishVideoFrame(void);
int fn_802C9A68(void);
int IsLetterbox(void);
int IsWidescreen(void);
s32 GetMilliseconds(void);  // milliseconds
f32 CalculateTimeDelta(void);  // seconds
extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height
extern s32 gLayoutWidth;  // layout width
extern s32 gLayoutHeight;  // layout height
extern f32 gWidescreenScale;  // aspect
}

ModuleTag lbl_8055F018;
UnkStatic7F lbl_8055F020;
static UnkStatic123 lbl_80497EF0;
s32 lbl_8055F024;
UIContext* lbl_8055F028;  // the root UI context
f32 gUIPulsePhase;         // pulse phase offset
f32 lbl_8055F030;         // pulse start time
u8 lbl_8055B998 = 1;      // pulsing enabled

extern "C" {

void WrapPairToRange(f32* a, f32* b, f32 lo, f32 hi, f32 range);
void SetUIVertex(UIVertex* v, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);
u32 ApplyTopUIAlpha(u32 color);

void InitializeUIDrawingContext(void) {
    ResetRandomGenerator(2);
    UIContextBegin();
    UIXform xf;
    xf.basis.m[0][0] = 1.0f;
    xf.basis.m[0][1] = 0.0f;
    xf.basis.m[0][2] = 0.0f;
    xf.basis.m[1][0] = 0.0f;
    xf.basis.m[1][1] = 1.0f;
    xf.basis.m[1][2] = 0.0f;
    xf.basis.m[2][0] = 0.0f;
    xf.basis.m[2][1] = 0.0f;
    xf.basis.m[2][2] = 1.0f;
    xf.translation.v[0] = 0.0f;
    xf.translation.v[1] = 0.0f;
    xf.translation.v[2] = 0.0f;
    lbl_8055F028 = CreateUIContext(&xf);
    AppendNodeToUIList(lbl_8055F028);
    InitializeFontSystem();
    InitializeBackgroundSystem();
    gArtStartCheck();
    ResetGTime();
    InitUiAnime();
}

void CleanupUIResources(void) {
    UpdateTopSlot();
    delete lbl_8055F028;
    fn_80236774();
    HandleArtCleanup();
    DeallocateBackgrounds();
    FreeFontTracker();
    UIContextEnd();
}

void DrawAnimatedWidget(f32 x, u32 color, int flags, f32 y, f32 z, f32 w, f32 h, f32 speed, f32 t, f32 margin) {
    f32 x0 = x;
    f32 y0 = y;
    f32 x1 = x0 + w;
    f32 y1 = y0 + h;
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
    BeginTexturedDrawWithMatrix(-1, GetTopUIContext());
    color = ApplyTopUIAlpha(color);
    if (flags & 8) {
        l -= margin;
        r += margin;
        b -= margin;
        tp += margin;
    }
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
        UIVertex v[4] __attribute__((aligned(16)));
        SetUIVertex(&v[0], color, wx0, wy0, z, 0.0f, 0.0f);
        SetUIVertex(&v[1], color, wx1, wy0, z, 1.0f, 0.0f);
        SetUIVertex(&v[2], color, wx0, wy1, z, 0.0f, 1.0f);
        SetUIVertex(&v[3], color, wx1, wy1, z, 1.0f, 1.0f);
        u16 idx[6] = {0, 3, 1, 0, 2, 3};
        fn_802C8DB8(v, 4, idx, 6);
    }
    UIVertex v[4] __attribute__((aligned(16)));
    SetUIVertex(&v[0], color, x0, y0, z, 0.0f, 0.0f);
    SetUIVertex(&v[1], color, x1, y0, z, 1.0f, 0.0f);
    SetUIVertex(&v[2], color, x0, y1, z, 0.0f, 1.0f);
    SetUIVertex(&v[3], color, x1, y1, z, 1.0f, 1.0f);
    u16 idx[6] = {0, 3, 1, 0, 2, 3};
    fn_802C8DB8(v, 4, idx, 6);
    EndTexturedDraw();
}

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
        DrawTextWithOutlineAndAlignment(text, font, color, align, x, wy, scale, a);
    }
    DrawTextWithOutlineAndAlignment(text, font, color, align, x, y0, scale, a);
}

void DrawTextScrollingY(const char* text, GTextFont* font, f32 x, f32 y, f32 a, f32 scale, u32 color, int align,
                 f32 speed, f32 t, f32 margin) {
    int lines = GetGTextFontHeight(font);
    f32 y0 = y + t * speed;
    f32 height = scale * lines;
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

void DrawColoredQuad(u32 color, f32 x0, f32 y0, f32 x1, f32 y1, f32 z) {
    BeginTexturedDrawWithMatrix(-1, GetTopUIContext());
    u32 c = ApplyTopUIAlpha(color);
    UIVertex v[4] __attribute__((aligned(16)));
    SetUIVertex(&v[0], c, x0, y0, z, 0.0f, 0.0f);
    SetUIVertex(&v[1], c, x1, y0, z, 0.0f, 0.0f);
    SetUIVertex(&v[2], c, x0, y1, z, 0.0f, 0.0f);
    SetUIVertex(&v[3], c, x1, y1, z, 0.0f, 0.0f);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    fn_802C8DB8(v, 4, idx, 6);
    EndTexturedDraw();
}

UIVertex CreateUIVertex(u32 color, f32 x, f32 y, f32 z, f32 u, f32 w) {
    UIVertex r;
    r.position.x = x;
    r.position.y = y;
    r.position.z = z;
    r.color = color;
    r.u = u;
    r.v = w;
    return r;
}

void ExtractColorComponents(u32 c, u8* a, u8* r, u8* g, u8* b) {
    *a = c >> 24;
    *r = c >> 16;
    *g = c >> 8;
    *b = c;
}

void DrawLoadingScreenElements(const void* m) {
    SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
    ClearRenderScreen(3);
    BeginRenderFrame();
    SetRenderCamera(m);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
}

void FinishUIFrame(void) {
    FinishRenderFrame();
    FinishVideoFrame();
}

// Stripped from ET; only its constant remains.
f32 UIDrawStrippedPeriod(void) { return 2.0f; }

void ResetTransformMatrix(UIXform* m) {
    m->basis.m[0][0] = 1.0f;
    m->basis.m[1][0] = 0.0f;
    m->basis.m[0][2] = 0.0f;
    m->basis.m[0][1] = 0.0f;
    m->basis.m[1][1] = 1.0f;
    m->basis.m[2][1] = 0.0f;
    m->basis.m[2][0] = 0.0f;
    m->basis.m[1][2] = 0.0f;
    m->basis.m[2][2] = 1.0f;
    m->translation.v[0] = 0.0f;
    m->translation.v[1] = 0.0f;
    m->translation.v[2] = -365.0f;
}


u32 ApplyTopUIAlpha(u32 color) {
    u8 a = 0;
    u8 r = 0;
    u8 g = 0;
    u8 b = 0;
    ExtractColorComponents(color, &a, &r, &g, &b);
    f32 k = GetTopUIContext()->alpha;
    return ARGB((int)(a * k), r, g, b);
}

void CalculateScreenPosition(f32* x, f32* y, int lx, int ly) {
    *x = lx - gLayoutWidth / 2;
    *y = gLayoutHeight / 2 - ly;
}

void WrapPairToRange(f32* a, f32* b, f32 lo, f32 hi, f32 range) {
    f32 x0 = *a;
    f32 x1 = *b;
    if (x0 < lo && x1 < lo) {
        f32 m = (x0 > x1) ? x0 : x1;
        int n = (int)((lo - m) / range) + 1;
        x0 += n * range;
        x1 += n * range;
    } else if (x0 > hi && x1 > hi) {
        f32 m = (x0 < x1) ? x0 : x1;
        int n = (int)((m - hi) / range) + 1;
        x0 -= n * range;
        x1 -= n * range;
    }
    *a = x0;
    *b = x1;
}

// Stripped from ET; only its constant remains.
f32 UIDrawStrippedRamp(void) { return 0.25f; }

void fn_80230DA0(void) {}

void SetUIPulsePhase(f32 t, f32 period) {
    lbl_8055F030 = t;
    gUIPulsePhase = fmod(t, period);
    if (gUIPulsePhase < 0.0f) {
        gUIPulsePhase += period;
    }
    gUIPulsePhase = period - gUIPulsePhase;
}

f32 fn_80230DF4(f32 t, f32 period) {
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

f32 fn_80230E54(f32 now, f32 period) {
    period = (period > 0.01f) ? period : 0.01f;
    f32 t = (now - lbl_8055F030) / period;
    if (t < 0.5f) {
        return t;
    }
    return fn_80230DF4(now, period);
}

void UpdateUIPulse(int real) {
    if (real == 1) {
        SetUIPulsePhase(GetMilliseconds() / 1000.0f, 2.0f);
    } else {
        SetUIPulsePhase(CalculateTimeDelta(), 2.0f);
    }
}

f32 GetUIPulse(int real) {
    if (!lbl_8055B998) {
        return 1.0f;
    }
    if (real == 1) {
        return fn_80230E54(GetMilliseconds() / 1000.0f, 2.0f);
    }
    return fn_80230E54(CalculateTimeDelta(), 2.0f);
}

void fn_80230F6C(u32* color) { *color = 0xFFFFCA44; }


static inline f32 Ramp(f32 x, f32 lo, f32 hi) { return Clamp01((x - lo) / (hi - lo)); }

void GetUIPulseGlow(u8* alpha, f32* grow, u32* color, int real) {
    f32 p = GetUIPulse(real);
    int a = (int)Lerp(255.0f, 0.0f, Ramp(p, 0.0f, 0.25f));
    a = (a > 0) ? a : 0;
    *alpha = (a < 255) ? a : 255;
    *grow = Lerp(0.0f, 0.4f, Ramp(p, 0.0f, 0.25f));
    fn_80230F6C(color);
}

void SetUIPulseEnabled(u8 on) { lbl_8055B998 = on; }


void CalculateScreenMargins(int* top, int* bottom, int* left, int* right) {
    f32 k = fn_802C9A68() ? 0.9f : 0.85f;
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

void DrawTexturedQuad(f32 x, f32 y, f32 w, f32 h, s32 tex, f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    BeginTexturedDrawWithMatrix(tex, GetTopUIContext());
    u32 c = ApplyTopUIAlpha(color);
    f32 z = 0.0f;
    UIVertex v[4] __attribute__((aligned(16)));
    SetUIVertex(&v[0], c, x, y, z, u0, v0);
    SetUIVertex(&v[1], c, x + w, y, z, u1, v0);
    SetUIVertex(&v[2], c, x, y - h, z, u0, v1);
    SetUIVertex(&v[3], c, x + w, y - h, z, u1, v1);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    fn_802C8DB8(v, 4, idx, 6);
    EndTexturedDraw();
}

void SetUIVertex(UIVertex* v, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w) {
    v->position.x = x;
    v->position.y = y;
    v->position.z = z;
    v->color = color;
    v->u = u;
    v->v = w;
}

char* FormatNumberWithCommas(char* buf, int size, u32 value) {
    int n = size - 1;
    int digits = n - (n - 1) / 3;
    u32 max = 1;
    for (int i = 0; i < digits; i++) {
        max *= 10;
    }
    u32 lim = max - 1;
    lim = MIN(value, lim);
    char* p = buf + size;
    *--p = 0;
    value = lim;
    int group = 4;
    --p;
    do {
        if (--group == 0) {
            *p-- = ',';
            group = 3;
        }
        *p-- = '0' + value % 10;
        value /= 10;
    } while (value);
    return p + 1;
}

}  // extern "C"
