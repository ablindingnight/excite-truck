// Times menu animations such as the blinking keyboard cursor and highlight pulses. The clock reports seconds
// from the last reset using the most recent window update.
// Menu drawing setup starts the clock. A regular window resumes it on opening and pauses it on closing.
// Dialogs leave that choice alone. Both kinds check the clock while open and during a closing fade.
// On resuming from a pause the game normally counts 16 milliseconds in place of the gap between windows.
// While HOME is showing, each clock update moves the starting time forward to exclude that interval.
// If the saved reading exceeds 10000 seconds, the next unpaused update resets the clock before taking
// a fresh reading. This limits rounding errors as elapsed time grows.
// Talks to: app, uidraw, widgetwin, widgets, uistyle, uianime, chalpath, evpath, caruimod, keyboard, kernel, homebtn.
#include "game/common.h"
#include "game/mathutil.h"
#include "game/gtime.h"
#include "game/kernel.h"
#include "game/homebtn.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"


u8 lbl_8055BA00 = 1;  // written, never read
s32 gTimeBase;  // base tick
s32 gGameTimePrevTick;  // previous tick
s32 gTimeNow;  // current tick
u8 gGameTimePaused;   // paused

// Checks the saved reading before updating it. More than 10000 seconds starts a fresh timing period.
void CheckTimePrecisionReset(void) {
    if (gTimeNow - gTimeBase > 10000000) {
        DebugPrint("gTime: auto-reset, running out of float precision");
        ResetGTime();
    }
}

// Returns the last recorded time since reset in seconds without reading the Wii clock again.
f32 GetElapsedSeconds(void) { return (gTimeNow - gTimeBase) / 1000.0f; }

// Takes the current time in milliseconds as the new starting point, then tries to refresh the saved reading.
void ResetGTime(void) {
    gTimeBase = GetMilliseconds();
    UpdateGlobalTime();
}

// Closing a window other than a dialog freezes updates until a regular window opens.
void PauseGameTime(void) { gGameTimePaused = 1; }

// When opening a regular window after a pause, shifts the starting time by the gap since the last update
// minus 16 milliseconds, keeping the starting time at least one millisecond after the first system time reading.
// Refreshes the reading even if the clock was already running.
void ResumeGameTime(void) {
    lbl_8055BA00 = 0;
    if (gGameTimePaused) {
        s32 d = GetMilliseconds() - gTimeNow;
        d = d + gTimeBase - 16;
        gTimeBase = MaxI(d, 1);
        gGameTimePaused = 0;
    }
    UpdateGlobalTime();
}

// Leaves a paused clock alone. Otherwise checks for a reset, then records the current time.
// While HOME is showing, shifts the starting time by the same interval so elapsed time holds still.
void UpdateGlobalTime(void) {
    if (!gGameTimePaused) {
        CheckTimePrecisionReset();
        s32 now = GetMilliseconds();
        if (IsHomeButtonActive()) {
            gTimeBase += now - gTimeNow;
        }
        gGameTimePrevTick = now;
        gTimeNow = now;
    }
}
