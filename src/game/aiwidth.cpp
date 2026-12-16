// AI car spacing (0x80139044-0x801390B0): half the current league's car length plus a one-foot margin.
// Names are guesses.
#include "game/common.h"
#include "game/aiwidth.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"

#include "game/league.h"



extern "C" {

void AiWidthBeginRace(const RaceOpts* race_options) {}

f32 GetAiCarHalfLength(void) { return 0.305f + GetLeague(-1)->carLen * 0.5f; }

}  // extern "C"


