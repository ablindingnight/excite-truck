// Registers a 12-byte memory-card chunk tagged 'Rep0' with no event callback (contents unidentified).
// Called by: app.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" void AddMemCardChunk(u32 code, u32 version, void* buf, s32 size, void (*cb)(int));

u8 gRepChunkData[0xC];

void RepInit(void) {
    AddMemCardChunk('Rep0', 0, gRepChunkData, sizeof(gRepChunkData), 0);
}

void RepShutdown(void) {}

extern "C" int RepGetRating(void) {
    return 0;
}
