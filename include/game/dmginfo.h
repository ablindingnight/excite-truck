#ifndef GAME_DMGINFO_H
#define GAME_DMGINFO_H
// Recent-damage records per car (dmginfo.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void InitializeDamageInfo(void);
void FreeDamageInfo(void);
void InitializeDamageSlots(void);
void UpdateDamageSlots(void);
}

#endif
