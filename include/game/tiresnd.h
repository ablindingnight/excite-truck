#ifndef GAME_TIRESND_H
#define GAME_TIRESND_H
// tiresnd.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class CarBody;
class TireSound;

extern "C" {
TireSound* CreateTireSound(CarBody* car);
}

#endif
