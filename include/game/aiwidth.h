#ifndef GAME_AIWIDTH_H
#define GAME_AIWIDTH_H
// Starting grid spacing and the empty race setup step in aiwidth.cpp.
#include "game/common.h"

f32 GetAiCarHalfLength(void);

struct RaceOpts;
void AiWidthBeginRace(const RaceOpts* race_options);

#endif
