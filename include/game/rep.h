#ifndef GAME_REP_H
#define GAME_REP_H
// RepInit registers a 12-byte memory-card chunk. RepShutdown is empty and RepGetRating returns zero.
#include "game/common.h"

int RepGetRating(void);

void RepShutdown(void);
void RepInit(void);

#endif
