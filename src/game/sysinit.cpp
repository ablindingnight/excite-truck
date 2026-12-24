// System init/shutdown pair: brings two subsystems up and down. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/random.h"
#include "game/res.h"
#include "game/sysinit.h"

extern "C" {
}


extern "C" {

void BeginAppResources(void) {
    ResetAllRandomGenerators();
    InitializeTocLib();
}

void CleanUpResources(void) {
    ResourceEnd();
    RandomEnd();
}

}  // extern "C"
