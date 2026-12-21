// AI car spacing: half the current league's car length plus a one-foot margin.
// Called by: aicar, aidriver, interlude, placecar. Names are guesses.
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


