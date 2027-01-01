// Race setup makes a damage and color record for each entry in the track's full vehicle list.
// The game then takes as many drivers and trucks as the event needs, working back from the end of each list.
// Rivals stay off, so trucks ignore the records they find by ID. The game keeps the records through Retry,
// Restart and replay and frees them after unloading the race.
// Talks to: gamedo, fwd1ea4b4.
#include "game/common.h"
#include "game/davmap.h"
#include "game/racesetup.h"
#include "game/moduletag.h"
#include "game/fwd1ea4b4.h"

// Create the records using the vehicle IDs and count from the track's original list.
// Neither creating nor freeing the records uses the separate race settings.
void BeginRaceCarStates(RaceSetup*, DAVMap* dav, int, int) {
    InitCarStateBlocks(dav->vehicles, dav->num_vehicles);
}

// Frees the global car state blocks and clears the array pointer, leaving the count unchanged.
void EndRaceCarStates(RaceSetup*, DAVMap*) {
    FreeCarStateBlocks();
}
