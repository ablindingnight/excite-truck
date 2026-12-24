#ifndef GAME_PANELVOL_H
#define GAME_PANELVOL_H
// panelvol.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class CollVolume;

extern "C" {
CollVolume* CreatePanelVolume(void);
}

#endif
