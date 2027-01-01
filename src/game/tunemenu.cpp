// Unused: this garage menu would let the player tune a truck. The truck selection screen never opens it.
// The game would build nine sliders. One would adjust maximum engine power and maximum torque together.
// The others would adjust mass, resistance to rotation, final drive ratio, spring stiffness,
// compression damping, rebound damping, grip and slip.
// Each setting would range from 25% to 175% of the value loaded for the truck, in steps of five
// percentage points. In the shipped game all nine settings stay at 100%, so this menu leaves the
// loaded values unchanged. Other adjustments to the truck still apply.
// Talks to: garage, carsetup, uiapi, autolyt, widgets.
#include "game/common.h"
#include "game/carsetup.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/keycode.h"
#include "game/tunemenu.h"



// Unused: the game would build the tuning menu for the selected chassis. Each slider would change
// its setting immediately. Back and OK would both close the menu and leave those changes in memory.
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
