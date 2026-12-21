// Begin and end the race's vehicle-state blocks. The begin wrapper takes the count and ID array
// from the vehicle map; both wrappers ignore the race-setup argument. Called by: gamedo.
#include "game/common.h"
#include "game/davmap.h"
#include "game/racesetup.h"
#include "game/moduletag.h"

extern "C" {
void InitCarStateBlocks(const s32* ids, int n);
void FreeCarStateBlocks(void);
}


extern "C" void BeginRaceCarStates(RaceSetup*, DAVMap* dav, int, int) {
    InitCarStateBlocks(dav->vehicles, dav->num_vehicles);
}

extern "C" void EndRaceCarStates(RaceSetup*, DAVMap*) {
    FreeCarStateBlocks();
}
