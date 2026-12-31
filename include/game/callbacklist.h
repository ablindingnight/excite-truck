#ifndef GAME_CALLBACKLIST_H
#define GAME_CALLBACKLIST_H
// sysupdate.cpp keeps one list per exit code. ExitWithCallbacks runs the selected list.
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif
// Up to four registered void(void) callbacks for one lifecycle event.
typedef struct CallbackList {
    // All five counts stay zero. Even the resource failure exit with code 2 runs no callbacks.
    s32 count;             // offset 0x0
    // A nonempty list would call these functions in order. Nothing registers one in this build.
    void (*fns[4])(void);  // offset 0x4
} CallbackList;
extern CallbackList gCallbackLists[];
#ifdef __cplusplus
}
#endif

#endif
