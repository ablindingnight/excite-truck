// A two-function unit (0x801EA4B4-0x801EA4C4): forwarders into another module. Names are guesses.
// InitCarStateBlocks calls carstate's InitializeCarStateBlocks and FreeCarStateBlocks calls FreeCarStates.
// Called from: fwd126b4.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void InitializeCarStateBlocks(const s32* ids, int n);
void FreeCarStates(void);
}


extern "C" {

void InitCarStateBlocks(const s32* ids, int n) { InitializeCarStateBlocks(ids, n); }

void FreeCarStateBlocks(void) { FreeCarStates(); }

}  // extern "C"
