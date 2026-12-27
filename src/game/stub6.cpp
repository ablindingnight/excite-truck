// gameloop.cpp uses Stub6ModeDraw and Stub6ModeKey for mode 3. The key handler returns zero.
// physics.cpp calls the init and shutdown hooks. carmodel.cpp tests gSkipLeftoverMaskedDraw for the remaining mask.
// A stripped unit: four empty functions and its statics.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/menu.h"
#include "game/stub6.h"

u8 gSkipLeftoverMaskedDraw;

int Stub6ModeKey(int) { return 0; }

void Stub6ModeDraw(void) {}

void OnPhysicsInit(void) {}

void OnPhysicsShutdown(void) {}
