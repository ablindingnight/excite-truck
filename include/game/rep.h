#ifndef GAME_REP_H
#define GAME_REP_H
// The game preserves 12 bytes named Rep0 in the save file. The unused reputation rating ignores them.
#include "game/common.h"

int RepGetRating(void);

void RepShutdown(void);
void RepInit(void);

#endif
