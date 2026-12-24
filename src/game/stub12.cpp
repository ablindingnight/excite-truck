// A stripped unit: the car light set constructor, 5 empty functions and its statics.
// Called by: gameloop. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"

// Constructor of the car light sets (game/carlights.h).
#include "game/carlights.h"
#include "game/stub12.h"

LightSet::LightSet(void) {}


extern "C" {

void OnEfxInit(void) {}

void OnEfxReset(void) {}

void OnEfxFree(void) {}

int Mode11Key(int) { return 0; }

void Mode11Draw(void) {}

}  // extern "C"
