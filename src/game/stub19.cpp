// A stripped unit (0x8023995C-0x802399AC): no code left, only its statics and the empty names of the three callback
// items. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"

// Never called, so the linker dropped it. But this is the first unit to make the three callback items, so their
// names are its copies; the game uses them, which keeps the unit. What else the function did is not known.
void StrippedMenu(void) {
    MenuItem items[] = {
        MenuItem((void (*)(void))0),
        MenuItem((void (*)(struct Window*))0),
        MenuItem((void (*)(int, float*, float))0),
    };
}
