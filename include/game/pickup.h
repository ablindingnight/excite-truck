#ifndef GAME_PICKUP_H
#define GAME_PICKUP_H
// Unused: the coin and star system would place items and report how many a truck collects.
#include "game/common.h"

enum CoinAreaPickupType {
    kCoinAreaCoin = 1,
    kCoinAreaRedCoin = 2,
    kCoinAreaBlueCoin = 3,
    kCoinAreaStar = 4,
    kCoinAreaTypeEnd = 6
};

// What CollectPickups returns: n[0..4] the pickups taken in this call, by type, and n[5] the number of done groups
// (enabled or not). All six are 0 when the car was not tracked on the last physics frame.
struct PickupCounts {
    // Unused: no shipped event has coin_file. Counts takes by type (slot 1 is scored); slot 5 counts done groups.
    s32 n[6];  // offset 0x0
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
