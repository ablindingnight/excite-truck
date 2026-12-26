#ifndef GAME_PICKUP_H
#define GAME_PICKUP_H
// Places pickup objects and handles collecting their rewards.
#include "game/common.h"

struct PickupCounts {
    s32 n[6];  // offset 0x0: per-type counts, [5] = number of groups already finished
};

void InitPickups(void);
void FreePickupObjMan(void);
void ResetPickups(void);
void DrawPickups(void);
void UpdatePickups(void);
PickupCounts CollectPickups(int player);
void EnablePickupGroups(int id);
void DisablePickupGroups(int id);

#endif
