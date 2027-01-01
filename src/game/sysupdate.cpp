// Keeps HOME and background work such as Wii Remote input running during startup, loading and play.
// If HOME opened while neither menus nor the race world were active, the game waits here for HOME to close.
// The wait keeps drawing frames and checking for background work without starting a second HOME wait.
// Ordinary checks run background tasks when more than 16 milliseconds have passed since the last run began.
// Graphics setup and the end of a video frame run them immediately after checking HOME.
// The separate request to abandon a race stays off. Quitting from the pause menu uses another route.
// If the resource loader gives up on a set, the game checks an empty exit list and stops.
// Adapted in part from upstream (github.com/orangedude27/excite-truck, CC0).
// Talks to: homebtn, bg, app, eventq, res, filecd, gx, vidsetup, gameloop, widgetwin, mmain, kernel.
#include "game/bg.h"
#include "game/homebtn.h"
#include "game/common.h"
#include "game/sysupdate.h"
#include "game/moduletag.h"
#include <revolution/OS/OSAlarm.h>
#include "game/kernel.h"

#include "game/callbacklist.h"

extern u8 gRaceAbortRequested;
// Finds the exit list for a code from -1 through 3. Giving up on a resource set uses exit code 2.
// Unused: an unsupported exit code would give no list.
static inline CallbackList *GetCallbackList(s32 id) {
    if (id >= -1 && id < 4) {
        return gCallbackLists + id + 1;
    }
    return 0;
}

// Runs but does nothing: all five exit lists are empty.
// Unused: the game would run any actions on the chosen list from first to last.
void RunCallbackList(s32 list_id) {
    CallbackList *list = GetCallbackList(list_id);
    if (list != 0) {
        for (s32 i = 0; i < list->count; i++) {
            list->fns[i]();
        }
    }
}

// Always reports no request to abandon the race. Checking does not clear the request.
int IsRaceAbortRequested(void) {
    return gRaceAbortRequested;
}

// Unused: the menus find no request to clear and direct track startup is off. Would clear the request.
void ClearRaceAbortRequest(void) {
    gRaceAbortRequested = 0;
}

// Checks for a HOME wait before running any background tasks that are due.
void UpdateSystem(void) {
    RunHomeMenu();
    UpdateBackgroundTasksIfDue();
}

// Checks HOME, then runs background tasks if more than 16 milliseconds have passed since the last run began.
void KeepSystemAlive(void) {
    UpdateSystem();
}

// Checks HOME and then runs background tasks regardless of how recently they ran.
void UpdateSystemNow(void) {
    RunHomeMenu();
    UpdateBackgroundTasksNow();
}

// Stops the game when the loader gives up on a resource set. A read error allows up to ten attempts in all.
// The list for that exit code has no actions to run.
void ExitWithCallbacks(s32 exit_code) {
    RunCallbackList(exit_code);
    PlatExitProcess(exit_code);
}


/* Callback lists -1..3. */
CallbackList gCallbackLists[5];

u8 gRaceAbortRequested;
