// Runs but does nothing: race physics reaches one empty step just after setting up the tire list
// and another just after freeing the list. Restarting race physics skips both.
// Talks to: phystask.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/stub7.h"


// Runs but does nothing: race setup then reserves space for timed actions. The game never adds any
// actions to that list.
void OnRacePhysicsInit(void) {}

// Runs but does nothing: race cleanup continues by freeing the list of interlude actions.
void OnRacePhysicsCleanup(void) {}
