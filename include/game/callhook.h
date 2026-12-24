#ifndef GAME_CALLHOOK_H
#define GAME_CALLHOOK_H
// Callback hooks (callhook.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void OnDtkInit(void);
int CallFunctionPointer(void (*fn)(void));
void CallHooksBegin(void);
void CallHooksEnd(void);
}

#endif
