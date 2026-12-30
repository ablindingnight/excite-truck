// System init/shutdown pair: brings two subsystems up and down.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/random.h"
#include "game/res.h"
#include "game/sysinit.h"



// Resets all random generators before initializing the table of contents library.
void BeginAppResources(void) {
    ResetAllRandomGenerators();
    InitializeTocLib();
}

// Ends the resource system and then calls the empty RandomEnd hook during shutdown.
void CleanUpResources(void) {
    ResourceEnd();
    RandomEnd();
}
