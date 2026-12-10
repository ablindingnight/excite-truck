// Loading-stage timer and full-screen fade (0x800123EC-0x800126B4). AppInit brackets its steps with
// LoadTimerBegin("app_begin", ...) / LoadTimerProgress(). Names are guesses.
// LoadTimerMark and LoadTimerProgress drive the loading bars from hard-coded expected durations.
// Talks to: mrender, kernel; used by app and raceload.
#include <string.h>
#include "game/common.h"
#include "game/mathutil.h"
#include "game/moduletag.h"
#include "game/halfblack.h"

extern "C" {
void Begin2DUntexturedDraw(void);
void DrawFilledRect(int x0, int y0, int x1, int y1, u32 color);
void End2DDraw(void);
u32 GetMilliseconds(void);  // tick count
}

extern s32 gLayoutWidth;  // screen width
extern s32 gLayoutHeight;  // screen height

struct LoadTimer {
    u8 active;       // offset 0x0
    char name[0x80]; // offset 0x1
    f32 progress;    // offset 0x84
    f32 duration;    // offset 0x88
    u32 start;       // offset 0x8C
    u32 elapsed;     // offset 0x90
};

u8 gLoadTimerInitialized;
u8 lbl_80558AD0 = 1;
LoadTimer gLoadTimer;

void DrawFade(f32 alpha) {
    Begin2DUntexturedDraw();
    DrawFilledRect(-20, -20, gLayoutWidth + 20, gLayoutHeight + 20, ClampByte(255.0f * alpha) << 24);
    End2DDraw();
}

void LoadTimerInit(void) {
    gLoadTimer.active = 0;
    memset(gLoadTimer.name, 0, sizeof(gLoadTimer.name));
    gLoadTimer.start = 0;
    gLoadTimer.duration = 0.0f;
    gLoadTimer.progress = 0.0f;
    gLoadTimerInitialized = 1;
}

void LoadTimerBegin(const char* name, int, int, f32 duration) {
    lbl_80558AD0 = 1;
    strncpy(gLoadTimer.name, name, sizeof(gLoadTimer.name) - 1);
    gLoadTimer.name[sizeof(gLoadTimer.name) - 1] = '\0';
    gLoadTimer.duration = duration;
    gLoadTimer.progress = 0.0f;
    gLoadTimer.start = GetMilliseconds();
    gLoadTimer.active = 1;
}

void LoadTimerMark(const char* name, f32 step) {
    f32 progress = gLoadTimer.progress + step;

    strncpy(gLoadTimer.name, name, sizeof(gLoadTimer.name) - 1);
    gLoadTimer.progress = progress;
    gLoadTimer.name[sizeof(gLoadTimer.name) - 1] = '\0';
    gLoadTimer.elapsed = GetMilliseconds() - gLoadTimer.start;
}

void LoadTimerProgress(void) {
    LoadTimerMark("ProgressUpdate", 100.0f);
}

void LoadTimerEnd(const char* name) {
    strncpy(gLoadTimer.name, name, sizeof(gLoadTimer.name) - 1);
    gLoadTimer.name[sizeof(gLoadTimer.name) - 1] = '\0';
    gLoadTimer.active = 0;
}

void DrawFade2(f32 alpha) {
    DrawFade(alpha);
}

void LoadTimerShutdown(void) {
    gLoadTimer.active = 0;
    memset(gLoadTimer.name, 0, sizeof(gLoadTimer.name));
    gLoadTimer.start = 0;
    gLoadTimer.duration = 0.0f;
    gLoadTimer.progress = 0.0f;
    gLoadTimerInitialized = 0;
}
