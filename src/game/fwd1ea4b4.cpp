// A two-function unit (0x801EA4B4-0x801EA4C4): forwarders into another module. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void InitializeCarStateBlocks(const s32* ids, int n);
void FreeCarStates(void);
}


extern "C" {

void fn_801EA4B4(const s32* ids, int n) { InitializeCarStateBlocks(ids, n); }

void fn_801EA4B8(void) { FreeCarStates(); }

}  // extern "C"
