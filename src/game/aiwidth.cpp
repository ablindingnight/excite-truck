// AI car spacing: half the current league's car length plus a one-foot margin.
// Called by: aicar, aidriver, interlude, placecar.
#include "game/common.h"
#include "game/aiwidth.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"

#include "game/league.h"
#include "game/units.h"



// Race setup caches no dimensions here. Grid spacing reads the league length on demand.
void AiWidthBeginRace(const RaceOpts* race_options) {}

// Adds a foot to half the league car length for grid placement and the gap to the car ahead.
f32 GetAiCarHalfLength(void) { return kFoot + GetLeague(-1)->carLen * 0.5f; }


