// A stripped unit (0x80296058-0x802960A0): the car light set
// constructor, 5 empty functions and its statics. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"

// Constructor of the car light sets (game/carlights.h).
#include "game/carlights.h"

LightSet::LightSet(void) {}


extern "C" {

void fn_8029605C(void) {}

void fn_80296060(void) {}

void fn_80296064(void) {}

int Mode11Key(int) { return 0; }

void Mode11Draw(void) {}

}  // extern "C"
