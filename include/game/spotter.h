#ifndef GAME_SPOTTER_H
#define GAME_SPOTTER_H
// spotter.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class CarBody;
class HybridDriver;

extern "C" {
void SpotterBegin(void);
void SpotterSetCar(CarBody*);
void SpotterEnd(void);
void SpotterReset(void);
void SpotterUpdate(void);
void SpotterOnApplyPackets(void);
void SpotterOnLap(HybridDriver*);
int IsSpotterStarted(void);
}

#endif
