// A drawing switch here stays off, so after drawing the separately placed parts of a truck body group, the game
// also draws any pieces left over, even in mirror races. The two physics steps here do nothing.
// The extra screen is unused.
// Unused: trucks with collisions disabled would blink out of view, but the game never enables that effect.
// Talks to: carmodel, physics, gameloop.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/menu.h"
#include "game/stub6.h"

u8 gSkipLeftoverMaskedDraw;

// Unused: this screen would leave the key for the game's usual input checks.
int Stub6ModeKey(int) { return 0; }

// Unused: the extra screen would draw nothing.
void Stub6ModeDraw(void) {}

// Runs but does nothing: physics setup calls this after resetting the drivers and before setting up debug drawing.
void OnPhysicsInit(void) {}

// Runs but does nothing: physics shutdown reaches this step before freeing the drivers and the stored setup data.
void OnPhysicsShutdown(void) {}
