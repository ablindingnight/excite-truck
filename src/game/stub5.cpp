// BetaMaster in betarace.cpp calls these hooks at construction, shutdown and reset.
// The other two hooks run during single-player car updates and when BetaMaster draws effects.
// A stripped unit: five empty functions and its module tag.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/stub5.h"

class CarBody;


// Provides an empty Excite race startup hook after the digit font is fetched and before rings are initialized.
void OnBetaMasterInit(void) {}

// Does nothing between clearing the Excite master pointer and shutting down rings.
void OnBetaMasterShutdown(void) {}

// Provides an empty hook at the start of the Excite race reset, before the coin check.
void OnBetaMasterReset(void) {}

// Does nothing for the unfinished solo player's car while the timer is at or below its limit.
void OnBetaMasterUpdatePlayerCar(CarBody*) {}

// Provides an empty effects hook before the ring set update, even when the viewed car is inactive.
void OnBetaMasterDrawEffects(void) {}
