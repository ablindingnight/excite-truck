// System init/shutdown pair (0x80129BD4-0x80129C24): brings two subsystems up and down. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void ResetAllRandomGenerators(void);
int InitializeTocLib(void);
void ResourceEnd(void);
void RandomEnd(void);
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
