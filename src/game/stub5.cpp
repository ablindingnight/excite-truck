// BetaMaster in betarace.cpp calls these hooks at construction, shutdown and reset.
// The other two hooks run during single-player car updates and when BetaMaster draws effects.
// A stripped unit: five empty functions and its module tag.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/stub5.h"

class CarBody;


void OnBetaMasterInit(void) {}

void OnBetaMasterShutdown(void) {}

void OnBetaMasterReset(void) {}

void OnBetaMasterUpdatePlayerCar(CarBody*) {}

void OnBetaMasterDrawEffects(void) {}
