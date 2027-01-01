// Before loading a race, the game makes one damage and colour record per entry in the track's full vehicle list.
// Rival tracking stays off, so trucks ignore the records they find and never save or restore damage through them.
// The records remain in memory until the game frees them after unloading the race.
// Talks to: fwd126b4, carstate.
#include "game/carstate.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/fwd1ea4b4.h"



// Creates and resets one record per entry in the track's vehicle list, keeping each vehicle ID
// before the game picks the trucks for this event.
void InitCarStateBlocks(const s32* ids, int n) { InitializeCarStateBlocks(ids, n); }

// Frees the records and clears the link to the list of records. The game keeps the old record count.
void FreeCarStateBlocks(void) { FreeCarStates(); }
