// world.cpp calls the world setup, teardown and update hooks.
// DeityCar::RecordLapCrossing in deity.cpp calls OnDeityCarUpdate just after car->Lap().
// Four empty functions and the unit's statics.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/stubs.h"


struct RaceSetup;

// Leaves the race setup unchanged between physics startup and height deformations. The skip flag stays clear.
void OnWorldSetup(RaceSetup*) {}

// Does nothing with the race setup when the world teardown hook runs between effects shutdown and racing line cleanup.
void OnWorldTeardown(RaceSetup*) {}

// Does nothing with the car index and lap time, passed when a car completes a timed lap, before its lap count rises.
void OnDeityCarUpdate(int, f32) {}

// Provides an empty world update hook after race AI runs and before the update duration is stored.
void OnWorldUpdate(void) {}
