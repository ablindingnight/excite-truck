// A stripped unit: five empty functions and its module tag. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/stub5.h"

class CarBody;


extern "C" {

void OnBetaMasterInit(void) {}

void OnBetaMasterShutdown(void) {}

void OnBetaMasterReset(void) {}

void OnBetaMasterUpdatePlayerCar(CarBody*) {}

void OnBetaMasterDrawEffects(void) {}

}  // extern "C"
