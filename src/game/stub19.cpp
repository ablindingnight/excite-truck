// Supplies the empty names used for menu actions when a window opens, closes or fades.
// Startup adds this file's tag to a list and prepares a menu end marker and a half-transparent black tint.
// Unused: the routine that would create three unnamed menu items is absent from the shipped game.
// Talks to: menuitem, uiapi, version.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"

// Unused: the missing routine would make three menu items with no names or actions. The game still uses
// the three empty names for other menus. Any other purpose of the original routine is unknown.
void StrippedMenu(void) {
    MenuItem items[] = {
        MenuItem((void (*)(void))0),
        MenuItem((void (*)(struct Window*))0),
        MenuItem((void (*)(int, float*, float))0),
    };
}
