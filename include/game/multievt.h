#ifndef GAME_MULTIEVT_H
#define GAME_MULTIEVT_H
#include "game/common.h"

extern u8 gUseSoloRace;

#ifdef __cplusplus
extern "C" {
#endif

int ChooseSingleRaceEvent(s32* track, s32* eve, s32* diff);
int ProcessMultiplayerEventChoice(s32* track, s32* eve, s32* extra);

#ifdef __cplusplus
}
#endif

#endif
