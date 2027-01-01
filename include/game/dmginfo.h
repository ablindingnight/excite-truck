#ifndef GAME_DMGINFO_H
#define GAME_DMGINFO_H
// The game maintains empty lists of recent hits for the trucks in a race.
#include "game/common.h"

void InitializeDamageInfo(void);
void FreeDamageInfo(void);
void InitializeDamageSlots(void);
void UpdateDamageSlots(void);

#endif
