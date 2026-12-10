#ifndef GAME_RJOY_H
#define GAME_RJOY_H
// rjoy.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int GetControllerConnectionStatus(s32 chan);
void StopRumble(s32 chan);

#ifdef __cplusplus
}
#endif

#endif
