// A stripped unit: the car light set constructor, 5 empty functions and its statics.
// Called by: gameloop.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"

// Constructor of the car light sets (game/carlights.h).
#include "game/carlights.h"
#include "game/stub12.h"

// Leaves the static car lights zeroed. Setup clears each count and looks for light joints at night or in rain.
LightSet::LightSet(void) {}


// Provides an empty effects startup hook after fire initialization.
void OnEfxInit(void) {}

// Does nothing between the car light and emitter resets.
void OnEfxReset(void) {}

// Provides an empty effects teardown hook just before fire resources are released.
void OnEfxFree(void) {}

// Unused mode 11 key handler that would leave every key unhandled.
int Mode11Key(int) { return 0; }

// Unused mode 11 draw callback that would draw nothing.
void Mode11Draw(void) {}
