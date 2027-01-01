#ifndef GAME_TRAILER_H
#define GAME_TRAILER_H
// Unused: no shipped event requests a trailer. The separate damage hook in statepacket.h still runs.
#include "game/common.h"

class CollVolume;

CollVolume* CreateTrailer(void);
void ResetTrailer(int slot);

#endif
