#ifndef GAME_HOMEBTN_H
#define GAME_HOMEBTN_H
// homebtn.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int IsHomeButtonActive(void);
void SetUIActive(u8 idle);

#ifdef __cplusplus
}
#endif

#endif
