// Runs but does nothing: Excite Race, Versus and Tutorial call empty steps during race setup, reset,
// cleanup and effects drawing. Challenge skips them. In Excite Race and Tutorial, another empty step
// runs until the player's truck finishes or the race clock goes past the time limit.
// Talks to: betarace.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/stub5.h"

class CarBody;


// Runs but does nothing: called after fetching the digit font and before setting up rings.
void OnBetaMasterInit(void) {}

// Runs but does nothing: called just before ring cleanup.
void OnBetaMasterShutdown(void) {}

// Runs but does nothing: called at the start of the race reset before checking whether coins are enabled.
void OnBetaMasterReset(void) {}

// Runs but does nothing: in a one-player race, the game calls this step before the player's truck finishes,
// even if the computer drives. The clock can be stopped. The game skips the step once the time exceeds the limit.
void OnBetaMasterUpdatePlayerCar(CarBody*) {}

// Runs but does nothing: called before the ring update even if the truck in view is inactive.
void OnBetaMasterDrawEffects(void) {}
