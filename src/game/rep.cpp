// Registers a 12-byte block under the four-character code 'Rep0' (0x80019864-0x80019898). What
// AddMemCardChunk does with it is not known yet (a save-data or replay chunk is a guess).
#include "game/common.h"

extern "C" void AddMemCardChunk(u32 code, int, void* buf, int size, int);

ModuleTag lbl_8055D590;
u8 gRepChunkData[0xC];

void RepInit(void) {
    AddMemCardChunk('Rep0', 0, gRepChunkData, sizeof(gRepChunkData), 0);
}

void RepShutdown(void) {}

extern "C" int fn_80019888(void) {
    return 0;
}
