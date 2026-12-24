// A stripped unit: four empty functions and its statics. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/menu.h"
#include "game/stub6.h"

u8 gSkipLeftoverMaskedDraw;

extern "C" {

int Stub6ModeKey(int) { return 0; }

void Stub6ModeDraw(void) {}

void OnPhysicsInit(void) {}

void OnPhysicsShutdown(void) {}

}  // extern "C"
