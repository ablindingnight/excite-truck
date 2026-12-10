// A stripped unit (0x801AE59C-0x801AE600): four empty functions and its statics. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/menu.h"

u8 gSkipLeftoverMaskedDraw;

extern "C" {

int Stub6ModeKey(int) { return 0; }

void Stub6ModeDraw(void) {}

void OnPhysicsInit(void) {}

void OnPhysicsShutdown(void) {}

}  // extern "C"
