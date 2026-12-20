#ifndef GAME_CALLBACKLIST_H
#define GAME_CALLBACKLIST_H
// Small fixed-size lifecycle callback lists owned by unk_80127398.cpp (run on system exit/reset). Names are guesses.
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
