// Four empty functions and the unit's statics (0x8000D7F0-0x8000D82C).
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"


struct RaceSetup;

extern "C" void OnWorldSetup(RaceSetup*) {}

extern "C" void OnWorldTeardown(RaceSetup*) {}

extern "C" void OnDeityCarUpdate(int, f32) {}

extern "C" void fn_8000D7FC(void) {}
