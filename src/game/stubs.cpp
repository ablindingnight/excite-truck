// world.cpp calls the world setup, teardown and update hooks.
// DeityCar::RecordLapCrossing in deity.cpp calls OnDeityCarUpdate just after car->Lap().
// Four empty functions and the unit's statics.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/stubs.h"


struct RaceSetup;

void OnWorldSetup(RaceSetup*) {}

void OnWorldTeardown(RaceSetup*) {}

void OnDeityCarUpdate(int, f32) {}

void OnWorldUpdate(void) {}
