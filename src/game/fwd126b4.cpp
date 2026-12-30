// Begin and end the race's vehicle-state blocks. The begin wrapper takes the count and ID array
// from the vehicle map; both wrappers ignore the race-setup argument. Called by: gamedo.
#include "game/common.h"
#include "game/davmap.h"
#include "game/racesetup.h"
#include "game/moduletag.h"
#include "game/fwd1ea4b4.h"

// Initializes one car state block per vehicle in the supplied map.
void BeginRaceCarStates(RaceSetup*, DAVMap* dav, int, int) {
    InitCarStateBlocks(dav->vehicles, dav->num_vehicles);
}

// Frees the global car state blocks and clears the array pointer, leaving the count unchanged.
void EndRaceCarStates(RaceSetup*, DAVMap*) {
    FreeCarStateBlocks();
}
