// Tracks loading steps behind the scenes and draws the black fade when leaving a replay.
// At startup, before a track loads and when a race closes, a new timing period starts with zero progress.
// Each step records its name, adds its assigned amount to progress and records milliseconds since the period began.
// Menu or world setup can mark the period finished. The timer draws no loading bar and controls no wait.
// The fade runs separately. Choosing Next or Retry from the replay results darkens the race picture
// before the menu is drawn. Choosing View Replay closes the menu without starting this fade.
// The fade starts clear on the frame the player confirms, reaches solid black 59 frames later and stays black for
// one more frame. The game can still draw its separate whole-screen fade over the menu.
// Talks to: app, raceload, world, uiapi, kernel, replay, mrender.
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
    // The game records whether timing is underway but never checks before recording another step.
    // The step name and expected duration also go unread.
    u8 active;       // offset 0x0
    char name[0x80]; // offset 0x1
    // Sum of the step amounts. Only the next step reads the total.
    f32 progress;    // offset 0x84
    // Expected duration supplied at the start of a period. No calculation uses it.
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

// Initializes the timer, leaving the last elapsed time alone until the next step.
void LoadTimerInit(void) {
    LoadTimerClear();
    gLoadTimerInitialized = 1;
}

// Starts a named timing period with a new expected duration, zero progress and the current time in milliseconds.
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

// Adds 100 units of loading progress. Like any step, it measures elapsed time separately in milliseconds.
void LoadTimerProgress(void) {
    LoadTimerMark("ProgressUpdate", 100.0f);
}

// Stores the final name and marks timing finished. The game ignores the different numbers sent
// by menu and world setup. Another loading step can still add progress and record elapsed time.
void LoadTimerEnd(const char* name, int) {
    strncpy(gLoadTimer.name, name, sizeof(gLoadTimer.name) - 1);
    gLoadTimer.name[sizeof(gLoadTimer.name) - 1] = '\0';
    gLoadTimer.active = 0;
}

// Draws the black layer over the race picture as the player leaves a replay.
void DrawFade2(f32 alpha) {
    DrawFade(alpha);
}

// Clears the timer except for the last elapsed time and marks the timer shut down.
void LoadTimerShutdown(void) {
    LoadTimerClear();
    gLoadTimerInitialized = 0;
}
