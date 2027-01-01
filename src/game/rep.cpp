// Keeps a 12-byte copy of the save file's Rep0 section in memory. What the bytes mean is unknown.
// The copy starts at zero. Only loading Rep0 from a valid save replaces those bytes.
// The game copies the bytes unchanged before trying to write a save.
// Unused: the old unlock menu would get a reputation rating of zero regardless of the saved bytes.
// Talks to: app, mcsys, unlkmenu.
#include "game/common.h"
#include "game/rep.h"
#include "game/moduletag.h"
#include "game/mcsys.h"


u8 gRepChunkData[0xC];

// At startup, register version zero of the 12-byte Rep0 section. The game copies these bytes without conversion.
void RepInit(void) {
    AddMemCardChunk('Rep0', 0, gRepChunkData, sizeof(gRepChunkData), 0);
}

// Unused: the title loop never returns to shutdown. This step would leave the saved bytes alone.
void RepShutdown(void) {}

// Unused: would always return a reputation rating of zero to the old unlock menu.
int RepGetRating(void) {
    return 0;
}
