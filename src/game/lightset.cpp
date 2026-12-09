// Player tires (0x80279370-0x80279464): four tires for each of four players, reset to their defaults.
// Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/units.h"

struct TireState {
    f32 v[3];  // offset 0x0
    f32 w[3];  // offset 0xC
    f32 c;     // offset 0x18
    f32 d;     // offset 0x1C
};

/* Helper name unproven */
struct PlayerTires {
    u8 on;                  // offset 0x0
    u8 pad1[0x1F];
    TireState preset[4];  // offset 0x20
};

PlayerTires gPlayerTires[4];

extern "C" {

void ResetPlayerTires(int i);

void ResetAllPlayerTires(void) {
    for (int i = 0; i < 4; i++) {
        ResetPlayerTires(i);
    }
}

void fn_802793AC(void) {}

void ResetPlayerTires(int i) {
    PlayerTires* s = &gPlayerTires[i];
    s->on = 0;
    for (int k = 0; k < 4; k++) {
        s->preset[k].v[0] = s->preset[k].v[1] = s->preset[k].v[2] = FToK(60.0f);
        s->preset[k].w[0] = s->preset[k].w[1] = s->preset[k].w[2] = 1.0f;
        s->preset[k].c = 25.0f;
        s->preset[k].d = 35.0f;
    }
}

}  // extern "C"
