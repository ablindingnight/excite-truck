#ifndef GAME_CALLBACKLIST_H
#define GAME_CALLBACKLIST_H
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif
typedef struct CallbackList {
    s32 count;
    void (*fns[4])(void);
} CallbackList;
extern CallbackList gCallbackLists[];
#ifdef __cplusplus
}
#endif

#endif
