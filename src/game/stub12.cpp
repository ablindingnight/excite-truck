// Runs but does nothing: the extra steps here leave truck lights alone at startup and change nothing
// when race effects start, reset or finish.
// Unused: a screen the game never selects would draw nothing and handle no button presses.
// Talks to: carlights, efxman, gameloop.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"

// Constructor of the car light sets (game/carlights.h).
#include "game/carlights.h"
#include "game/stub12.h"

// Leaves the static car lights zeroed. Setup clears each count and looks for light joints at night or in rain.
LightSet::LightSet(void) {}


// Runs but does nothing: this follows another empty step. The game sets up fire effects later.
void OnEfxInit(void) {}

// Runs but does nothing: this follows an empty truck light reset and comes before the game
// resets particle emitters and screen tints.
void OnEfxReset(void) {}

// Runs but does nothing: the game calls this just before releasing fire effects.
void OnEfxFree(void) {}

// Unused: would leave every button press unhandled.
int Mode11Key(int) { return 0; }

// Unused: would draw nothing for this screen.
void Mode11Draw(void) {}
