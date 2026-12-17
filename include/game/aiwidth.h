#ifndef GAME_AIWIDTH_H
#define GAME_AIWIDTH_H
// aiwidth.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {

f32 GetAiCarHalfLength(void);

struct RaceOpts;
void AiWidthBeginRace(const RaceOpts* race_options);

}

#endif
