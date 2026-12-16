// System init/shutdown pair (0x80129BD4-0x80129C24): brings two subsystems up and down. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/random.h"

extern "C" {
int InitializeTocLib(void);
void ResourceEnd(void);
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
