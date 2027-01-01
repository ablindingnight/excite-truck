// Standard starting grid spacing uses half the league's 6.2 m truck length plus one foot (0.305 m).
// Adding a full truck length and two more feet to those 3.405 m puts rows 10.215 m apart along the racing line.
// On the grid, a computer driver measures the straight-line distance between the centres of its truck
// and the truck immediately ahead in the same column. A gap above 10.215 m raises the initial target speed.
// A smaller gap can lower that speed. The front row skips this comparison.
// Talks to: league, aidriver, placecar, aicar, interlude.
#include "game/common.h"
#include "game/aiwidth.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"

#include "game/league.h"
#include "game/units.h"



// Runs but does nothing: this step of race setup is empty. The grid calculation reads the length when needed.
void AiWidthBeginRace(const RaceOpts* race_options) {}

// Adds one foot to half the league's truck length.
// Unused: a second way to place trucks at the start during an interlude would use this same distance.
// The first placement rule already handles every race start that meets the second rule's condition.
f32 GetAiCarHalfLength(void) { return kFoot + GetLeague(-1)->carLen * 0.5f; }


