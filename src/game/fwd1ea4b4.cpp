// A two-function unit: forwarders into another module.
// InitCarStateBlocks calls carstate's InitializeCarStateBlocks and FreeCarStateBlocks calls FreeCarStates.
// Called from: fwd126b4.
#include "game/carstate.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/fwd1ea4b4.h"



// Creates and resets a state block for each vehicle ID in the race setup map before preload.
void InitCarStateBlocks(const s32* ids, int n) { InitializeCarStateBlocks(ids, n); }

// Releases the car state array after race unload and clears its pointer, leaving the count unchanged.
void FreeCarStateBlocks(void) { FreeCarStates(); }
