// System init/shutdown pair (0x80129BD4-0x80129C24): brings two subsystems up and down. Names are guesses.
#include "game/common.h"

extern "C" {
void ResetAllRandomGenerators(void);
void InitializeTocLib(void);
void ResourceEnd(void);
void fn_80129C60(void);
}

ModuleTag lbl_8055DFD8;

extern "C" {

void fn_80129BD4(void) {
    ResetAllRandomGenerators();
    InitializeTocLib();
}

void CleanUpResources(void) {
    ResourceEnd();
    fn_80129C60();
}

}  // extern "C"
