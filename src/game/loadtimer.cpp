// Loading-stage timer and full-screen fade. AppInit brackets its steps with
// LoadTimerBegin("app_begin", ...) / LoadTimerProgress().
// LoadTimerMark and LoadTimerProgress drive the loading bars from hard-coded expected durations.
// Talks to: mrender, kernel.
#include "game/vidsetup.h"
#include <string.h>
#include "game/common.h"
#include "game/kernel.h"
#include "game/loadtimer.h"
#include "game/mrender.h"
#include "game/mathutil.h"
#include "game/moduletag.h"
#include "game/halfblack.h"



struct LoadTimer {
    // The load timer is only written: nothing reads active, name or duration.
    u8 active;       // offset 0x0
    char name[0x80]; // offset 0x1
    // Sum of the LoadTimerMark steps; only LoadTimerMark reads it.
    f32 progress;    // offset 0x84
    // LoadTimerBegin's expected time (preload_track: 45345, probably ms); never read.
    f32 duration;    // offset 0x88
    // GetMilliseconds() at LoadTimerBegin.
    u32 start;       // offset 0x8C
    // Milliseconds from start to the last mark; never read.
    u32 elapsed;     // offset 0x90
};

u8 gLoadTimerInitialized;
u8 lbl_80558AD0 = 1;  // written, never read
LoadTimer gLoadTimer;

// Covers the whole layout (and 20 beyond its edges) with black at the given opacity, 0 to 1.
void DrawFade(f32 alpha) {
    Begin2DUntexturedDraw();
    DrawFilledRect(-20, -20, gLayoutWidth + 20, gLayoutHeight + 20, ClampByte(255.0f * alpha) << 24);
    End2DDraw();
}

// Clears the active flag, name, start, duration and progress.
static inline void LoadTimerClear(void) {
    gLoadTimer.active = 0;
    memset(gLoadTimer.name, 0, sizeof(gLoadTimer.name));
    gLoadTimer.start = 0;
    gLoadTimer.duration = 0.0f;
    gLoadTimer.progress = 0.0f;
}

// Clears the timer and marks it initialised.
void LoadTimerInit(void) {
    LoadTimerClear();
    gLoadTimerInitialized = 1;
}

// Starts a stage called name with its expected duration, taking the start time.
void LoadTimerBegin(const char* name, int, int, f32 duration) {
    lbl_80558AD0 = 1;
    strncpy(gLoadTimer.name, name, sizeof(gLoadTimer.name) - 1);
    gLoadTimer.name[sizeof(gLoadTimer.name) - 1] = '\0';
    gLoadTimer.duration = duration;
    gLoadTimer.progress = 0.0f;
    gLoadTimer.start = GetMilliseconds();
    gLoadTimer.active = 1;
}

// Adds step to the progress, stores the name and the time since the stage began.
void LoadTimerMark(const char* name, f32 step) {
    f32 progress = gLoadTimer.progress + step;

    strncpy(gLoadTimer.name, name, sizeof(gLoadTimer.name) - 1);
    gLoadTimer.progress = progress;
    gLoadTimer.name[sizeof(gLoadTimer.name) - 1] = '\0';
    gLoadTimer.elapsed = GetMilliseconds() - gLoadTimer.start;
}

// Marks a progress step of 100.
void LoadTimerProgress(void) {
    LoadTimerMark("ProgressUpdate", 100.0f);
}

// Stores the name and stops the timer. The second argument is not used (callers pass 0 or 1).
void LoadTimerEnd(const char* name, int) {
    strncpy(gLoadTimer.name, name, sizeof(gLoadTimer.name) - 1);
    gLoadTimer.name[sizeof(gLoadTimer.name) - 1] = '\0';
    gLoadTimer.active = 0;
}

// Just DrawFade.
void DrawFade2(f32 alpha) {
    DrawFade(alpha);
}

// Clears the timer and marks it as not initialised.
void LoadTimerShutdown(void) {
    LoadTimerClear();
    gLoadTimerInitialized = 0;
}
