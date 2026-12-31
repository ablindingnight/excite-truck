// LoadRaceModeEves in gamedo.cpp calls OnRollCallPlayersInitialized after InitializePlayers in the roll call loop.
// A stripped unit: 1 empty function and its statics.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/stub10.h"


// Unused empty hook after player setup in the roll call loop that head-to-head mode skips.
void OnRollCallPlayersInitialized(void) {}
