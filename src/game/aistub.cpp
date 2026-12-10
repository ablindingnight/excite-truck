// AI hooks (0x8013A1E8-0x8013A264): empty per-race and per-car callbacks the AI driver calls into.
// Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"


extern "C" {

void OnAiGridSetup(int n) {}

void OnAiRaceDataFreed(void) {}

void OnAiRaceReset(void) {}

void AiStubModeDraw(void) {}

int AiStubModeKey(int) { return 0; }

void OnAiCarActivated(s32 idx) {}

void fn_8013A204(s32 idx) {}

void OnAiPhysicsResumed(void) {}

}  // extern "C"
