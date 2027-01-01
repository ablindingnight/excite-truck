// Runs but does nothing: three empty steps run during race setup, world updates and cleanup.
// A fourth runs after the game records a truck's lap time and before the truck's lap count rises.
// Talks to: world, deity.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/stubs.h"


struct RaceSetup;

// Runs but does nothing: every race world setup reaches this step after physics setup begins and before
// terrain deformation begins. The race settings stay unchanged.
void OnWorldSetup(RaceSetup*) {}

// Runs but does nothing: leaves the race settings unchanged after effects shut down and before racing lines are freed.
void OnWorldTeardown(RaceSetup*) {}

// Runs but does nothing: receives the truck number and last lap time after the game records a timed lap
// and before the lap count rises. The game skips this step when starting the first lap or regaining a lap
// lost by crossing backwards. The game also skips it once the truck finishes or the finishing order is locked.
void OnDeityCarUpdate(int, f32) {}

// Runs but does nothing: follows an empty update for computer drivers. The game then records how long
// the world update took.
void OnWorldUpdate(void) {}
