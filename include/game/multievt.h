#ifndef GAME_MULTIEVT_H
#define GAME_MULTIEVT_H

// Single-race and multiplayer event-selection menu entry points (multievt.cpp).
#include "game/common.h"

extern "C" {
int ChooseSingleRaceEvent(s32* track, s32* eve, s32* diff);
int ProcessMultiplayerEventChoice(s32* track, s32* eve, s32* extra);
}

extern u8 gUseSoloRace;

#endif
