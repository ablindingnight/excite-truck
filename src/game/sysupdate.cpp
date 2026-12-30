// Pumps the home menu and background tasks, and tracks race abort requests.
// On exit, runs the callback list for the exit code before calling PlatExitProcess.
// Adapted in part from upstream (github.com/orangedude27/excite-truck, CC0).
#include "game/bg.h"
#include "game/homebtn.h"
#include "game/common.h"
#include "game/sysupdate.h"
#include "game/moduletag.h"
#include <revolution/OS/OSAlarm.h>
#include "game/kernel.h"

#include "game/callbacklist.h"

extern u8 gRaceAbortRequested;
// Callback list `id` (-1..3), or 0.
static inline CallbackList *GetCallbackList(s32 id) {
    if (id >= -1 && id < 4) {
        return gCallbackLists + id + 1;
    }
    return 0;
}

// Calls every callback registered in list `list_id`.
void RunCallbackList(s32 list_id) {
    CallbackList *list = GetCallbackList(list_id);
    if (list != 0) {
        for (s32 i = 0; i < list->count; i++) {
            list->fns[i]();
        }
    }
}

// Reads the race abort byte without clearing it. It starts at zero and nothing in this build sets it nonzero.
int IsRaceAbortRequested(void) {
    return gRaceAbortRequested;
}

// Writes zero to the race abort byte. This build has no matching request setter.
void ClearRaceAbortRequest(void) {
    gRaceAbortRequested = 0;
}

// No parameters: the home-button poll and the background tick both take none (homebtn.cpp, bg.cpp).
void UpdateSystem(void) {
    RunHomeMenu();
    UpdateBackgroundTasksIfDue();
}

// Runs the Home menu, then the background tasks if more than 16 ms have passed since they last ran.
void KeepSystemAlive(void) {
    UpdateSystem();
}

// Runs the Home menu and then updates background tasks without checking whether they are due.
void UpdateSystemNow(void) {
    RunHomeMenu();
    UpdateBackgroundTasksNow();
}

// Checks for callbacks, then calls PlatExitProcess, which panics. All five callback lists stay empty.
void ExitWithCallbacks(s32 exit_code) {
    RunCallbackList(exit_code);
    PlatExitProcess(exit_code);
}


/* Callback lists -1..3. */
CallbackList gCallbackLists[5];

u8 gRaceAbortRequested;
