// AI hooks: empty per-race and per-car callbacks the AI driver calls into.
// Called by: aidriver, gameloop, physics.
#include "game/aistub.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"


// The empty grid hook receives the full entry count including any trailing extras.
void OnAiGridSetup(int n) {}

// This teardown hook does nothing. The individual car records still exist when it runs.
void OnAiRaceDataFreed(void) {}

// Adds no work after the race reset rebuilds the proximity data.
void OnAiRaceReset(void) {}

// Unused mode 2 has no display to draw.
void AiStubModeDraw(void) {}

// Mode 2 is never selected. Its key handler would pass every key through.
int AiStubModeKey(int) { return 0; }

// The empty activation hook runs after the proximity system sees the car and before its active flag is set.
void OnAiCarActivated(s32 idx) {}

// This empty hook runs after each car's active byte is cleared even if the byte was already zero.
void OnAiCarDeactivated(s32 idx) {}

// The resume request calls this empty hook immediately, before physics acts on the request.
void OnAiPhysicsResumed(void) {}
