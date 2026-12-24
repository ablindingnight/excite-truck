// Four empty functions and the unit's statics.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/stubs.h"


struct RaceSetup;

extern "C" void OnWorldSetup(RaceSetup*) {}

extern "C" void OnWorldTeardown(RaceSetup*) {}

extern "C" void OnDeityCarUpdate(int, f32) {}

extern "C" void OnWorldUpdate(void) {}
