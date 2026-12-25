// System init/shutdown pair: brings two subsystems up and down.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/random.h"
#include "game/res.h"
#include "game/sysinit.h"



void BeginAppResources(void) {
    ResetAllRandomGenerators();
    InitializeTocLib();
}

void CleanUpResources(void) {
    ResourceEnd();
    RandomEnd();
}
