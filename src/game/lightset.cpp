// Resets tyre records that the game writes but never reads. At startup the game prepares four sets
// of records, each with a blank truck name and the same starting values for all four tyres.
// When the game first connects the controls to a new player truck, it resets that player's set.
// Resetting the same truck or handing control between the player and the computer skips this tyre reset.
// After the race, before the player can retry or watch a replay, the game records the truck name
// and gives all four tyres a different set of values.
// Talks to: cartype, playcar, springcar.
#include "game/common.h"
#include "game/lightset.h"
#include "game/playertires.h"
#include "game/moduletag.h"
#include "game/units.h"


PlayerTires gPlayerTires[4];

// Clear each player's truck name and give all four tyres the same starting values.
void ResetAllPlayerTires(void) {
    for (int i = 0; i < 4; i++) {
        ResetPlayerTires(i);
    }
}

// Unused: shutdown would call this empty step after car setup cleanup. The title screen loop never returns.
void LightSetEnd(void) {}

// Clear one player's truck name and restore the same defaults for all four tyres.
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
