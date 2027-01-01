#ifndef GAME_CARINFO_H
#define GAME_CARINFO_H
// Race displays can find a truck by setup order or by its place in the latest race standings.

struct CarDef;

#include "game/common.h"
#include "game/deity.h"
#include "game/racesetup.h"

struct CarDrawState;  // game/carbody.h

// GetCarInfo returns one of eight 0xBC-byte records. Each holds the draw state pointer, race state and car setup.

struct CarInfo {
    // Marks a player truck for awards checks and camera selection.
    // Unused: a remote truck would need a connection, which the game always reports as absent.
    u8 active;         // offset 0x0
    // Truck number in setup order. The game uses the number supplied at setup to work out the list lengths.
    // Unused: the saved copy of the number would identify the truck, but nothing reads that copy.
    s32 index;         // offset 0x4
    CarDrawState*
        draw;  // offset 0x8: the car's draw state in the frame buffer (CarModel::InitializeDashboardGauges sets it)
    DState params;     // offset 0xC, the race state, copied from the deity each frame
    CarDef setup;      // offset 0x44, who drives what
};

// carinfo.cpp's functions, as it defines them.

void InitializeCarManager(void);
void FreeCarInfo(void);
void InitializeCarInfo(int idx, CarDrawState* draw, const CarDef* setup);
s32 GetRealCarSlotCount(void);
CarInfo* GetCarInfo(int i);
CarInfo* GetCarInfoByOrder(int i);
CarInfo* GetCarInfoByIndex(int i);  // Same as GetCarInfo. Neither checks the index.
void SetCarParamsAndOrder(int idx, const DState* p);
void SetCarSetupType(int idx, s32 type);
void SetCarDrawState(int idx, CarDrawState* draw);

#endif
