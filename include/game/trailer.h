#ifndef GAME_TRAILER_H
#define GAME_TRAILER_H
// trailer.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class CollVolume;

CollVolume* CreateTrailer(void);
void ResetTrailer(int slot);

#endif
