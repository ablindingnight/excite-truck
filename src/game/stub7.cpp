// phystask.cpp calls OnRacePhysicsInit after setting up the tire list and OnRacePhysicsCleanup after freeing it.
// A stripped unit: 2 empty functions and its statics.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/stub7.h"


// Does nothing between tire list initialization and alarm event setup.
void OnRacePhysicsInit(void) {}

// Provides an empty race cleanup hook after freeing the tire list and before freeing the interlude action list.
void OnRacePhysicsCleanup(void) {}
