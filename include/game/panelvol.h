#ifndef GAME_PANELVOL_H
#define GAME_PANELVOL_H
// Factory for the race's loose body panels. See cardmg.h for ShedPanel.
#include "game/common.h"

class CollVolume;

CollVolume* CreatePanelVolume(void);

#endif
