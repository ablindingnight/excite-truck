// Begin and end the race's vehicle-state blocks. The begin wrapper takes the count and ID array
// from the vehicle map; both wrappers ignore the race-setup argument.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void InitCarStateBlocks(void* p, s32 n);
void FreeCarStateBlocks(void);
}

struct Unk_800126B4 {
    u8 unk0[0x24];
    s32 unk24;  // offset 0x24
    u8 unk28[4];  // offset 0x28
};


extern "C" void BeginRaceCarStates(void*, Unk_800126B4* obj, int, int) {
    InitCarStateBlocks(obj->unk28, obj->unk24);
}

extern "C" void EndRaceCarStates(void*, void*) {
    FreeCarStateBlocks();
}
