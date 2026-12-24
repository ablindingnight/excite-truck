// A two-function unit: forwarders into another module. Names are guesses.
// InitCarStateBlocks calls carstate's InitializeCarStateBlocks and FreeCarStateBlocks calls FreeCarStates.
// Called from: fwd126b4.
#include "game/carstate.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/fwd1ea4b4.h"

extern "C" {
}


extern "C" {

void InitCarStateBlocks(const s32* ids, int n) { InitializeCarStateBlocks(ids, n); }

void FreeCarStateBlocks(void) { FreeCarStates(); }

}  // extern "C"
