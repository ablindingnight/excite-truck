#ifndef GAME_RECORDS_H
#define GAME_RECORDS_H
// records.cpp's functions that other files call, as it defines them.
#include "game/common.h"

int IsScoreShown(void);
s32 RecordsGetScore(int i, int level, u8* best);

#endif
