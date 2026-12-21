// AI hooks: empty per-race and per-car callbacks the AI driver calls into.
// Called by: aidriver, gameloop, physics. Names are guesses.
#include "game/aistub.h"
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

void OnAiCarDeactivated(s32 idx) {}

void OnAiPhysicsResumed(void) {}

}  // extern "C"
