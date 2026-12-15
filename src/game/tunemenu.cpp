// Tuning menu (0x80257C10-0x80257FB8): the garage screen's sliders for a car's handling scales.
// Names are guesses apart from the layout and element names.
// Main function: ShowCarTuneMenu (mass, mass moment, power...). Talks to: carsetup, opsound; called from garage.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/keycode.h"

// Handling scales edited by the garage sliders.
struct TuneScales {
    f32 mass;        // offset 0x0
    f32 massMoment;  // offset 0x4
    f32 power;       // offset 0x8
    f32 gearRatio;   // offset 0xC
    f32 bump;        // offset 0x10
    f32 rebound;     // offset 0x14
    f32 spring;      // offset 0x18
    f32 grip;        // offset 0x1C
    f32 slip;        // offset 0x20
};

extern "C" {
TuneScales* FindOrAddTweakMultiplier(const char*);  // the current car's scales
}


extern "C" void ShowCarTuneMenu(const char* chassis) {
    TuneScales* t = FindOrAddTweakMultiplier(chassis);
    int steps = 30;
    f32 lo = 0.25f;
    f32 hi = 1.75f;
    MenuItem items[] = {
        SliderRow("mass", &t->mass, lo, hi),
        MenuItem("mass", 2, &steps, 0, 0),
        SliderRow("mass_moment", &t->massMoment, lo, hi),
        MenuItem("mass_moment", 2, &steps, 0, 0),
        SliderRow("power", &t->power, lo, hi),
        MenuItem("power", 2, &steps, 0, 0),
        SliderRow("gear_ratio", &t->gearRatio, lo, hi),
        MenuItem("gear_ratio", 2, &steps, 0, 0),
        SliderRow("spring", &t->spring, lo, hi),
        MenuItem("spring", 2, &steps, 0, 0),
        SliderRow("bump", &t->bump, lo, hi),
        MenuItem("bump", 2, &steps, 0, 0),
        SliderRow("rebound", &t->rebound, lo, hi),
        MenuItem("rebound", 2, &steps, 0, 0),
        SliderRow("grip", &t->grip, lo, hi),
        MenuItem("grip", 2, &steps, 0, 0),
        SliderRow("slip", &t->slip, lo, hi),
        MenuItem("slip", 2, &steps, 0, 0),
        MenuItem(kKeyEscape, -1),
        MenuItem(kKeyEnter, -2),
        sMenuEnd,
    };
    MenuDesc desc = {"$garage.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, -999, -999, 1);
}
