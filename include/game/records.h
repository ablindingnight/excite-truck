#ifndef GAME_RECORDS_H
#define GAME_RECORDS_H
// The racing display can check for an extra score panel. The panel stays hidden.
#include "game/common.h"

int IsScoreShown(void);
s32 RecordsGetScore(int i, int level, u8* best);

#endif
