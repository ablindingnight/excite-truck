// Code 0x80127398-0x801274C8: the callback lists run from the Bink/streaming alarms and the static
// initializer of their queue. Compiled with the game flags (-proc generic); split from unk_80116BD4, whose
// Bink code is built for gekko scheduling. fn_801274C0 imported verbatim from the upstream project
// (github.com/orangedude27/excite-truck, CC0; file src/auto/text_801274C0_.c). Unit name is provisional.
#include "game/common.h"
#include "game/unk_80127398.h"
#include "game/moduletag.h"
#include <revolution/OS/OSAlarm.h>

extern "C" {

extern void RunHomeMenu(void);
extern void UpdateBackgroundTasksNow(void);
extern void UpdateBackgroundTasksIfDue(void);
extern void PlatExitProcess(s32);
typedef struct CallbackList {
    s32 count;
    void (*fns[4])(void);
} CallbackList;
extern CallbackList gCallbackLists[];

extern char gRaceAbortRequested;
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

char IsRaceAbortRequested(void) {
    return gRaceAbortRequested;
}

void ClearRaceAbortRequest(void) {
    gRaceAbortRequested = 0;
}

// No parameters: the home-button poll and the background tick both take none (homebtn.cpp, bg.cpp).
void UpdateSystem(void) {
    RunHomeMenu();
    UpdateBackgroundTasksIfDue();
}

void KeepSystemAlive(void) {
    UpdateSystem();
}

void UpdateSystemNow(void) {
    RunHomeMenu();
    UpdateBackgroundTasksNow();
}

void ExitWithCallbacks(s32 exit_code) {
    RunCallbackList(exit_code);
    PlatExitProcess(exit_code);
}


/* .bss owned by this unit (0x8041D728-0x8041D78C): callback lists -1..3. */
CallbackList gCallbackLists[5];

}  // extern "C"

/* .sbss owned by this unit (0x8055DF00-0x8055DF09). */
extern "C" char gRaceAbortRequested;
char gRaceAbortRequested;
