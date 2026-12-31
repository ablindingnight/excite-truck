// Split-screen overlay: with more than one player view, a divider down the
// middle of the screen, a progress bar per player beside it (filled by race distance, with a car
// icon), and the START/FINISH labels at the ends of the bars.
// The truck icon is mpov_car.tex. Talks to: mrender, dashhelper, texture, world, amaster.
#include "game/amaster.h"
#include "game/common.h"
#include "game/vidsetup.h"
#include "game/idealline.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/rvec.h"
#include "game/locstring.h"
#include "game/raceprog.h"
#include "game/carbody.h"
#include "game/carinfo.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/clamp01.h"
#include "game/dashhelper.h"
#include "game/vec3_inl.h"
#include "game/splitscr.h"

// CarInfo: game/carinfo.h; its draw state: game/carbody.h (0x2C8 = distance along this lap).

s32 gSplitScreenCarTexture;  // car icon texture; 0 until first loaded, -2 once forgotten

// One vertex at (x, y) in bar space: x in [-1, 1] across the divider, y in [0, 1] up the screen.
void DrawBarVertex(u32 color, int idx, f32 x, f32 y, f32 u, f32 v) {
    f32 px = gScreenWidth * Lerp(0.49f, 0.51f, (x - -1.0f) / 2.0f);
    f32 py = gScreenHeight * Lerp(0.93f, 0.07f, y);
    RVec3 p(px, py, 0.0f);
    AddStripDrawVertex(p.x, p.y, p.z, u, v, color, idx);
}

// Draws two thin white strips across the divider at the ends of the progress bars (bar y 0 to 0.005 and 0.995 to 1).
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

// With multiple views, DrawSplitScreenOverlay draws the bar and messages if any view's car is racing.
int IsAnyViewCarRacing(void) {
    for (int i = 0; i < GetViewCount(); i++) {
        if (IsCarRacing(GetViewCar(i))) {
            return 1;
        }
    }
    return 0;
}

// For each view whose car is racing, draws a fading marker and the car icon at its progress along the whole race
// (distance over laps times the lap length), on the left for view 0 and the right for the others.
void DrawCarPositionIndicators(void) {
    f32 lapLen = GetCenterLineLength();
    f32 total = lapLen * GetRaceProgress()->laps;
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
            f32 p = (dist + (lap - 1) * lapLen) / total;
            p = MinF(1.0f, p);
            int a = (int)LerpRange(0.0f, 0.02f, 0.0f, 255.0f, p);
            u32 color = (a << 24) | ((i == 0 ? 0xFFFF0000 : 0xFF0000FF) & 0xFFFFFF);
            u32 dark = color & 0xFF7F7F7F;
            f32 side = (i == 0) ? -1.0f : 1.0f;
            f32 iconScale = 3.0f;
            f32 iconX = side * iconScale;
            f32 margin = 2.0f * (0.01f * iconScale);
            f32 y = LerpRange(0.0f, 1.0f, margin, 1.0f, p);
            if ((u8)a) {
                Begin2DDrawUnscaled(-1);
                BeginStripDraw(6);
                DrawBarVertex(color & 0xFFFFFF, 0, side, y, 0.0f, 0.0f);
                DrawBarVertex(dark & 0xFFFFFF, 0, 0.0f, y, 0.0f, 0.0f);
                f32 y2 = MaxF(0.0f, y - 0.05f);
                DrawBarVertex(color, 1, side, y2, 0.0f, 0.0f);
                DrawBarVertex(dark, 1, 0.0f, y2, 0.0f, 0.0f);
                y2 = MaxF(0.0f, y2 - LerpRange(0.1f, 0.5f, 0.07f, 0.25f, y2));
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

// Adds a divider vertex with the given position and color, zero depth and UVs. Nonzero idx requests a triangle.
static inline void DividerVertex(u32 color, int idx, f32 x, f32 y) {
    RVec3 p(x, y, 0.0f);
    AddStripDrawVertex(p.x, p.y, p.z, 0.0f, 0.0f, color, idx);
}

// Draws the divider down the middle of the screen as strips that fade to clear toward the sides; it is 1.5 times as
// wide at the ends as between 0.08 and 0.92 of the height.
void DrawSplitScreenDivider(void) {
    Begin2DDrawUnscaled(-1);
    BeginStripDraw(0x10);
    f32 ys[4] = {0.0f, 0.08f, 0.92f, 1.0f};
    f32 w = 0.5f * (0.01f * gScreenWidth);
    f32 ws[4] = {1.5f * w, w, w, 1.5f * w};
    f32 cx = gScreenWidth / 2.0f;
    for (int i = 0; i < 4; i++) {
        f32 height = gScreenHeight;
        DividerVertex(0x00404040, i > 0, cx + ws[i], ys[i] * height);
        DividerVertex(0xFF404040, i > 0, cx, gScreenHeight * ys[i]);
    }
    for (int i = 0; i < 4; i++) {
        DividerVertex(0x00404040, i > 0, cx - ws[i], gScreenHeight * ys[i]);
        DividerVertex(0xFF404040, i > 0, cx, gScreenHeight * ys[i]);
    }
    EndStripDraw();
    EndTexturedDraw();
}

// Prints the START label at 0.07 of the screen height from the bottom and the FINISH label at 0.93.
void DrawSplitScreenMessages(void) {
    ValMatrix saved = *GetCameraMatrix();
    ValMatrix m;
    GetScreenCameraFrame(&m);
    ScaleVector(&m.rot.y, m.rot.y, -1.0f);
    SetRenderCamera(&m);
    static LocString finish("SplitScreen:FINISH");
    static LocString start("SplitScreen:START");
    FormatAndPrintText(0.75f, -1, 0xC, 0.5f * gScreenWidth, 3.0f + 0.07f * gScreenHeight, start.Get());
    f32 margin = 4.0f;
    f32 y = 0.93f * gScreenHeight + margin;
    FormatAndPrintText(0.75f, -1, 0x24, 0.5f * gScreenWidth, y, finish.Get());
    SetRenderCamera(&saved);
}

// Loads mpov_car.tex for the car position markers on the split-screen progress bar.
void LoadSplitScreenCarTexture(void) { gSplitScreenCarTexture = LoadTextureByName("mpov_car.tex", 0); }

// Passes the split-screen car texture ID to gxForgetTexture unless it is already -2, then leaves the ID at -2.
void ForgetSplitScreenCarTexture(void) {
    if (gSplitScreenCarTexture != -2) {
        gxForgetTexture(gSplitScreenCarTexture);
        gSplitScreenCarTexture = -2;
    }
}

// With more than one view: the divider, the bars and labels while any viewed car is racing, and the position markers,
// with fog off.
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
