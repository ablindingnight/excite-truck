#ifndef GAME_STUB5_H
#define GAME_STUB5_H
// stub5.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class CarBody;

extern "C" {
void OnBetaMasterInit(void);
void OnBetaMasterShutdown(void);
void OnBetaMasterReset(void);
void OnBetaMasterUpdatePlayerCar(CarBody*);
void OnBetaMasterDrawEffects(void);
}

#endif
