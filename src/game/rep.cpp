// Registers a 12-byte memory-card chunk tagged 'Rep0' with no event callback (contents unidentified).
// Called by: app.
#include "game/common.h"
#include "game/rep.h"
#include "game/moduletag.h"
#include "game/mcsys.h"


u8 gRepChunkData[0xC];

// Registers the 12-byte Rep0 memory card chunk at version zero with no callback.
void RepInit(void) {
    AddMemCardChunk('Rep0', 0, gRepChunkData, sizeof(gRepChunkData), 0);
}

// Empty Rep0 shutdown hook. The shipped menu loop never returns to call it.
void RepShutdown(void) {}

// Returns zero for the unused unlock menu. The rating ignores the registered Rep0 data.
int RepGetRating(void) {
    return 0;
}
