#ifndef GAME_TIRELIST_H
#define GAME_TIRELIST_H
// Race setup and cleanup manage a list of tire records that the game never reads.
#include "game/common.h"

void InitializeTireList(void);
void FreeTireList(void);

#endif
