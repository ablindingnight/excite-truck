// Light sets (0x80279370-0x80279464): four sets of four light presets, reset to their defaults.
// Names are guesses.
#include "game/common.h"
#include "game/units.h"

struct LightPreset {
    f32 v[3];  // offset 0x0
    f32 w[3];  // offset 0xC
    f32 c;     // offset 0x18
    f32 d;     // offset 0x1C
};

/* Helper name unproven */
struct LightPresetSet {  // not carlights.h's LightSet
    u8 on;                  // offset 0x0
    u8 pad1[0x1F];
    LightPreset preset[4];  // offset 0x20
};

LightPresetSet lbl_804A16E8[4];
ModuleTag lbl_8055F5F8;

extern "C" {

void ResetLightPreset(int i);

void ResetAllLightPresets(void) {
    for (int i = 0; i < 4; i++) {
        ResetLightPreset(i);
    }
}

void fn_802793AC(void) {}

void ResetLightPreset(int i) {
    LightPresetSet* s = &lbl_804A16E8[i];
    s->on = 0;
    for (int k = 0; k < 4; k++) {
        s->preset[k].v[0] = s->preset[k].v[1] = s->preset[k].v[2] = FToK(60.0f);
        s->preset[k].w[0] = s->preset[k].w[1] = s->preset[k].w[2] = 1.0f;
        s->preset[k].c = 25.0f;
        s->preset[k].d = 35.0f;
    }
}

}  // extern "C"
