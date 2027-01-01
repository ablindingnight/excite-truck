#ifndef GAME_SPOTTER_H
#define GAME_SPOTTER_H
// Unused: the radio spotter would report race events. The game always finds the spotter switched off.
#include "game/common.h"

class CarBody;
class HybridDriver;

void SpotterBegin(void);
void SpotterSetCar(CarBody*);
void SpotterEnd(void);
void SpotterReset(void);
void SpotterUpdate(void);
void SpotterOnApplyPackets(void);
void SpotterOnLap(HybridDriver*);
int IsSpotterStarted(void);

#endif
