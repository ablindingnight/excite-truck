// Global game time: tick bookkeeping with pause/resume, a seconds accessor and an
// auto-reset before the float conversion loses precision.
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

// Calls ResetGTime when the stored time is more than 10,000,000 milliseconds past the base.
void CheckTimePrecisionReset(void) {
    if (gTimeNow - gTimeBase > 10000000) {
        DebugPrint("gTime: auto-reset, running out of float precision");
        ResetGTime();
    }
}

// Converts the cached millisecond difference since the current game time base to seconds.
f32 GetElapsedSeconds(void) { return (gTimeNow - gTimeBase) / 1000.0f; }

// Sets the time base to the current millisecond reading and calls UpdateGlobalTime.
void ResetGTime(void) {
    gTimeBase = GetMilliseconds();
    UpdateGlobalTime();
}

// Pauses cached clock updates on leaving a non-dialog window. ResumeGameTime adjusts the base and restarts them.
void PauseGameTime(void) { gGameTimePaused = 1; }

// Unpauses gTime (RunWindow calls it as a window with sound opens): gTimeBase moves on by the time since the last
// update less 16 ms, so the elapsed time resumes 16 ms past where it stopped.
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

// Advances gTime to GetMilliseconds unless paused; while the HOME menu shows, gTimeBase moves with it so the elapsed
// time holds still. RunWindow's frame loops, ResetGTime and ResumeGameTime call it.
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
