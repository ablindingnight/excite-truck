// Starts all seven random number sequences with the same two seeds and prepares to load files from disc.
// The game loads the tables of contents from tocres.res before it queues files for background loading.
// A fresh race attempt gives three sequences new seeds. Replay reuses those three pairs of seeds.
// Talks to: app, random, res.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/random.h"
#include "game/res.h"
#include "game/sysinit.h"



// Resets the random numbers first, then sets up file loading.
void BeginAppResources(void) {
    ResetAllRandomGenerators();
    InitializeTocLib();
}

// Unused: the title screen keeps the menus running. Shutdown would free the background loading queue,
// the space reserved for loading files and the tables of contents. If any file sets remained loaded,
// the game would stop. With no file sets left, the final random number cleanup would do nothing.
void CleanUpResources(void) {
    ResourceEnd();
    RandomEnd();
}
