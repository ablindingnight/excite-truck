#ifndef GAME_CALLBACKLIST_H
#define GAME_CALLBACKLIST_H
// sysupdate.cpp keeps one list per exit code. ExitWithCallbacks runs the selected list.
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif
// Up to four registered void(void) callbacks for one lifecycle event.
typedef struct CallbackList {
    s32 count;             // offset 0x0
    void (*fns[4])(void);  // offset 0x4
} CallbackList;
extern CallbackList gCallbackLists[];
#ifdef __cplusplus
}
#endif

#endif
