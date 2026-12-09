// Split-screen overlay (0x802057A8-0x802062E8): with more than one player view, a divider down the
// middle of the screen, a progress bar per player beside it (filled by race distance, with a car
// icon), and the START/FINISH labels at the ends of the bars. Names are guesses apart from the
// keys and the texture name.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/locstring.h"
#include "game/raceprog.h"
#include "game/carbody.h"
#include "game/carinfo.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/clamp01.h"

// CarInfo: game/carinfo.h; its draw state: game/carbody.h (0x2C8 = distance along this lap).
extern "C" {
extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height
void Begin2DDrawUnscaled(int tex);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void EndStripDraw(void);
void EndTexturedDraw(void);
PlainValMatrix* GetCameraMatrix(void);
void GetScreenCameraFrame(PlainValMatrix* m);
void SetRenderCamera(PlainValMatrix* cam);
void FormatAndPrintText(f32 scale, u32 color, int flags, f32 x, f32 y, const char* fmt, ...);
s32 LoadTextureByName(const char* name, int flags);  // load texture
void gxForgetTexture(s32 tex);
int SetFogEnabled(int on);
int GetViewCount(void);       // player views
int GetViewCar(int view);  // car of a view
int IsCarRacing(int car);   // car is racing
CarInfo* GetCarInfo(int car);
f32 GetCenterLineLength(void);      // lap length
}

static inline f32 Ramp(f32 x, f32 lo, f32 hi) { return Clamp01((x - lo) / (hi - lo)); }

u32 lbl_8055ED68 = ARGB(0xFF, 0xFF, 0, 0);
s32 gSplitScreenCarTexture;  // car icon texture

extern "C" {

// One vertex at (x, y) in bar space: x in [-1, 1] across the divider, y in [0, 1] down the screen.
void DrawBarVertex(u32 color, int idx, f32 x, f32 y, f32 u, f32 v) {
    f32 px = (f32)gScreenWidth * Lerp(0.49f, 0.51f, (x - -1.0f) / 2.0f);
    f32 py = (f32)gScreenHeight * Lerp(0.93f, 0.07f, y);
    RVec3 p(px, py, 0.0f);
    AddStripDrawVertex(p.x, p.y, p.z, u, v, color, idx);
}

void DrawSplitBar(void) {
    Begin2DDrawUnscaled(-1);
    BeginStripDraw(0x20);
    DrawBarVertex(-1, 0, -1.0f, 0.0f, 0.0f, 0.0f);
    DrawBarVertex(-1, 0, 1.0f, 0.0f, 0.0f, 0.0f);
    DrawBarVertex(-1, 1, -1.0f, 0.005f, 0.0f, 0.0f);
    DrawBarVertex(-1, 1, 1.0f, 0.005f, 0.0f, 0.0f);
    DrawBarVertex(-1, 0, -1.0f, 0.995f, 0.0f, 0.0f);
    DrawBarVertex(-1, 0, 1.0f, 0.995f, 0.0f, 0.0f);
    DrawBarVertex(-1, 1, -1.0f, 1.0f, 0.0f, 0.0f);
    DrawBarVertex(-1, 1, 1.0f, 1.0f, 0.0f, 0.0f);
    EndStripDraw();
    EndTexturedDraw();
}

int IsAnyViewCarRacing(void) {
    for (int i = 0; i < GetViewCount(); i++) {
        if (IsCarRacing(GetViewCar(i))) {
            return 1;
        }
    }
    return 0;
}

void DrawCarPositionIndicators(void) {
    f32 lapLen = GetCenterLineLength();
    f32 total = lapLen * (f32)GetRaceProgress()->laps;
    int n = GetViewCount();
    for (int i = 0; i < n; i++) {
        int car = GetViewCar(i);
        if (IsCarRacing(car)) {
            CarInfo* cp = GetCarInfo(car);
            int lap = cp->params.lap;
            f32 dist = cp->draw->lapDist;
            if (lap == 0) {
                lap = 1;
                dist = 0.0f;
            }
            f32 p = (dist + (f32)(lap - 1) * lapLen) / total;
            p = MinF(1.0f, p);
            int a = (int)Lerp(0.0f, 255.0f, Ramp(p, 0.0f, 0.02f));
            u32 color = (a << 24) | ((i == 0 ? 0xFFFF0000 : 0xFF0000FF) & 0xFFFFFF);
            u32 dark = color & 0xFF7F7F7F;
            f32 side = (i == 0) ? -1.0f : 1.0f;
            f32 iconScale = 3.0f;
            f32 iconX = side * iconScale;
            f32 margin = 2.0f * (0.01f * iconScale);
            f32 y = Lerp(margin, 1.0f, Ramp(p, 0.0f, 1.0f));
            if ((u8)a) {
                Begin2DDrawUnscaled(-1);
                BeginStripDraw(6);
                DrawBarVertex(color & 0xFFFFFF, 0, side, y, 0.0f, 0.0f);
                DrawBarVertex(dark & 0xFFFFFF, 0, 0.0f, y, 0.0f, 0.0f);
                f32 y2 = MaxF(0.0f, y - 0.05f);
                DrawBarVertex(color, 1, side, y2, 0.0f, 0.0f);
                DrawBarVertex(dark, 1, 0.0f, y2, 0.0f, 0.0f);
                y2 = MaxF(0.0f, y2 - Lerp(0.07f, 0.25f, Ramp(y2, 0.1f, 0.5f)));
                DrawBarVertex(color & 0xFFFFFF, 1, side, y2, 0.0f, 0.0f);
                DrawBarVertex(dark & 0xFFFFFF, 1, 0.0f, y2, 0.0f, 0.0f);
                EndStripDraw();
                EndTexturedDraw();
            }
            if (gSplitScreenCarTexture != -2) {
                Begin2DDrawUnscaled(gSplitScreenCarTexture);
                BeginStripDraw(4);
                DrawBarVertex(-1, 0, iconX, y, 1.0f, 0.0f);
                DrawBarVertex(-1, 0, 0.0f, y, 1.0f, 1.0f);
                y -= margin;
                DrawBarVertex(-1, 1, iconX, y, 0.0f, 0.0f);
                DrawBarVertex(-1, 1, 0.0f, y, 0.0f, 1.0f);
                EndStripDraw();
                EndTexturedDraw();
            }
        }
    }
}

static inline void DividerVertex(u32 color, int idx, f32 x, f32 y) {
    RVec3 p(x, y, 0.0f);
    AddStripDrawVertex(p.x, p.y, p.z, 0.0f, 0.0f, color, idx);
}

void DrawSplitScreenDivider(void) {
    Begin2DDrawUnscaled(-1);
    BeginStripDraw(0x10);
    f32 ys[4] = {0.0f, 0.08f, 0.92f, 1.0f};
    f32 w = 0.5f * (0.01f * (f32)gScreenWidth);
    f32 ws[4] = {1.5f * w, w, w, 1.5f * w};
    f32 cx = (f32)gScreenWidth / 2.0f;
    for (int i = 0; i < 4; i++) {
        f32 height = (f32)gScreenHeight;
        DividerVertex(0x00404040, i > 0, cx + ws[i], ys[i] * height);
        DividerVertex(0xFF404040, i > 0, cx, (f32)gScreenHeight * ys[i]);
    }
    for (int i = 0; i < 4; i++) {
        DividerVertex(0x00404040, i > 0, cx - ws[i], (f32)gScreenHeight * ys[i]);
        DividerVertex(0xFF404040, i > 0, cx, (f32)gScreenHeight * ys[i]);
    }
    EndStripDraw();
    EndTexturedDraw();
}

void DrawSplitScreenMessages(void) {
    PlainValMatrix saved;
    saved = *GetCameraMatrix();
    PlainValMatrix m;
    GetScreenCameraFrame(&m);
    m.basis.y.x *= -1.0f;
    m.basis.y.y *= -1.0f;
    m.basis.y.z *= -1.0f;
    SetRenderCamera(&m);
    static LocString finish("SplitScreen:FINISH");
    static LocString start("SplitScreen:START");
    FormatAndPrintText(0.75f, -1, 0xC, 0.5f * (f32)gScreenWidth, 3.0f + 0.07f * (f32)gScreenHeight, start.Get());
    f32 margin = 4.0f;
    f32 y = 0.93f * (f32)gScreenHeight + margin;
    FormatAndPrintText(0.75f, -1, 0x24, 0.5f * (f32)gScreenWidth, y, finish.Get());
    SetRenderCamera(&saved);
}

void LoadCarTexture(void) { gSplitScreenCarTexture = LoadTextureByName("mpov_car.tex", 0); }

void ForgetSplitScreenCarTexture(void) {
    if (gSplitScreenCarTexture != -2) {
        gxForgetTexture(gSplitScreenCarTexture);
        gSplitScreenCarTexture = -2;
    }
}

void DrawSplitScreenOverlay(void) {
    if (GetViewCount() > 1) {
        int old = SetFogEnabled(0);
        DrawSplitScreenDivider();
        if (IsAnyViewCarRacing()) {
            DrawSplitBar();
            DrawSplitScreenMessages();
        }
        DrawCarPositionIndicators();
        SetFogEnabled((u8)old);
    }
}

}  // extern "C"
