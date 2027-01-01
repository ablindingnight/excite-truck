// Versus divider and race progress. DrawWorld calls here after drawing both views, until the event
// has been complete for over four seconds. Single views, including replay, skip the overlay.
// Race setup loads mpov_car.tex even for one view. Teardown releases it.
// The divider appears before the green flag. After the flag a viewed truck counts as racing until it
// finishes, is knocked out or runs past the time limit. While either races, two white marks and the
// START and FINISH labels bracket the course. Each racing truck gets an icon if the texture is available.
// The trail is independent of the texture. It fades in over the first 2 percent of the whole race,
// red on the left for the first view and blue on the right for the second. Before the first crossing
// the icon sits at START. Then its position includes completed laps and distance along this lap.
// Talks to: gameloop, world, amaster, betarace, carbody, idealline, dashhelper, mrender, texture.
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

// Map bar coordinates to screen pixels. The end marks span x -1 to 1, the icons reach -3 or 3. Y grows upward.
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

// Position each racing view's truck by total race progress. Trail alpha rises over the first 2 percent.
// Draw the icon separately if its texture is available, even at zero progress.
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

// Flip the screen camera's Y axis for START near the bottom and FINISH near the top, then restore it.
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
