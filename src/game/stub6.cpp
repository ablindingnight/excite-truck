// gameloop.cpp uses Stub6ModeDraw and Stub6ModeKey for mode 3. The key handler returns zero.
// physics.cpp calls the init and shutdown hooks. carmodel.cpp tests gSkipLeftoverMaskedDraw for the remaining mask.
// Stub6ModeDraw, OnPhysicsInit and OnPhysicsShutdown are empty.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/menu.h"
#include "game/stub6.h"

u8 gSkipLeftoverMaskedDraw;

// Unused mode 3 key callback that would leave the key for the general handler.
int Stub6ModeKey(int) { return 0; }

// Unused game mode 3 draw callback with no drawing commands.
void Stub6ModeDraw(void) {}

// Does nothing after physics drivers reset and before the physics debug drawing handler is installed.
void OnPhysicsInit(void) {}

// Provides an empty shutdown hook before the physics drivers and initialization stream are freed.
void OnPhysicsShutdown(void) {}
