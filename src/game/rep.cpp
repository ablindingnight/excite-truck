// Registers a 12-byte memory-card chunk tagged 'Rep0' with no event callback (contents unidentified).
// Called by: app.
#include "game/common.h"
#include "game/rep.h"
#include "game/moduletag.h"
#include "game/mcsys.h"


u8 gRepChunkData[0xC];

void RepInit(void) {
    AddMemCardChunk('Rep0', 0, gRepChunkData, sizeof(gRepChunkData), 0);
}

void RepShutdown(void) {}

extern "C" int RepGetRating(void) {
    return 0;
}
