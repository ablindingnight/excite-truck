// Tuning menu: the garage screen's sliders for a car's handling scales.
// Names are guesses apart from the layout and element names.
// Main function: ShowCarTuneMenu (mass, mass moment, power...). Talks to: carsetup, opsound; called from garage.
#include "game/common.h"
#include "game/carsetup.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/keycode.h"
#include "game/tunemenu.h"



// Shows the "$garage.lyt" dialog for the chassis's tweak multipliers: mass, mass_moment, power, gear_ratio, spring,
// bump, rebound, grip and slip, each a slider from 0.25 to 1.75 followed by a type 2 item on steps (30).
void ShowCarTuneMenu(const char* chassis) {
    TweakMul* t = FindOrAddTweakMultiplier(chassis);
    int steps = 30;
    f32 lo = 0.25f;
    f32 hi = 1.75f;
    MenuItem items[] = {
        SliderRow("mass", &t->mass, lo, hi),
        MenuItem("mass", UIMAP_INT, &steps, 0, 0),
        SliderRow("mass_moment", &t->inertia, lo, hi),
        MenuItem("mass_moment", UIMAP_INT, &steps, 0, 0),
        SliderRow("power", &t->engine, lo, hi),
        MenuItem("power", UIMAP_INT, &steps, 0, 0),
        SliderRow("gear_ratio", &t->drive, lo, hi),
        MenuItem("gear_ratio", UIMAP_INT, &steps, 0, 0),
        SliderRow("spring", &t->spring, lo, hi),
        MenuItem("spring", UIMAP_INT, &steps, 0, 0),
        SliderRow("bump", &t->bump, lo, hi),
        MenuItem("bump", UIMAP_INT, &steps, 0, 0),
        SliderRow("rebound", &t->rebound, lo, hi),
        MenuItem("rebound", UIMAP_INT, &steps, 0, 0),
        SliderRow("grip", &t->grip, lo, hi),
        MenuItem("grip", UIMAP_INT, &steps, 0, 0),
        SliderRow("slip", &t->slip, lo, hi),
        MenuItem("slip", UIMAP_INT, &steps, 0, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        MenuItem(kKeyEnter, kUIDialogOk),
        sMenuEnd,
    };
    MenuDesc desc = {"$garage.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}
