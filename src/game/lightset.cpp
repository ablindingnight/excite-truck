// Player tires: four tires for each of four players, reset to their defaults.
// Called by: cartype, playcar.
#include "game/common.h"
#include "game/lightset.h"
#include "game/playertires.h"
#include "game/moduletag.h"
#include "game/units.h"


PlayerTires gPlayerTires[4];

// Resets the tire name and four tire parts for each of the four player slots.
void ResetAllPlayerTires(void) {
    for (int i = 0; i < 4; i++) {
        ResetPlayerTires(i);
    }
}

// Empty hook after CarSetupEnd in race shutdown. The normal front end never reaches that teardown.
void LightSetEnd(void) {}

// Resets gPlayerTires[i] to its defaults, no name and four equal presets (ResetAllPlayerTires, HybridDriver::Connect).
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
