// Runs but does nothing: startup reaches one empty step after setting up unlocks and a second after
// the game ignores eight different requests to set up memory card menus and messages.
// Unused: the title screen keeps the menus running, so the game never reaches the empty shutdown routine.
// Talks to: app.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/blendpair.h"
#include "game/halfblack.h"

#include "game/unkstatics16.h"
#include "game/stub18.h"


// Runs but does nothing: follows unlock setup and precedes another empty step for road sounds.
void OnAppInit(void) {}

// Runs but does nothing: the game has just ignored eight requests to set up memory card menus and messages,
// including the prompts to format a card and overwrite a save.
void OnAppMemCardCallbacksSet(void) {}

// Unused: this would do nothing between the empty road sound cleanup and the release of the unlock table.
void OnAppShutdown(void) {}
