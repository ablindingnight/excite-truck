// Player tires: four tires for each of four players, reset to their defaults.
// Called by: cartype, playcar. Names are guesses.
#include "game/common.h"
#include "game/lightset.h"
#include "game/playertires.h"
#include "game/moduletag.h"
#include "game/units.h"


/* Helper name unproven */

PlayerTires gPlayerTires[4];

extern "C" {

void ResetPlayerTires(int i);

void ResetAllPlayerTires(void) {
    for (int i = 0; i < 4; i++) {
        ResetPlayerTires(i);
    }
}

void LightSetEnd(void) {}

void ResetPlayerTires(int i) {
    PlayerTires* s = &gPlayerTires[i];
    s->name[0] = 0;
    for (int k = 0; k < 4; k++) {
        s->parts[k].pos[0] = s->parts[k].pos[1] = s->parts[k].pos[2] = FToK(60.0f);
        s->parts[k].scl[0] = s->parts[k].scl[1] = s->parts[k].scl[2] = 1.0f;
        s->parts[k].a = 25.0f;
        s->parts[k].b = 35.0f;
    }
}

}  // extern "C"
