#ifndef GAME_CARINFO_H
#define GAME_CARINFO_H

struct CarDef;

#include "game/common.h"
#include "game/deity.h"
#include "game/racesetup.h"

struct CarDrawState;  // game/carbody.h

// carinfo.cpp's per-slot car record (0xBC; GetCarInfo returns one of the eight). Names are guesses; draw, lap, state,
// driver and slot come from the units that read them.

struct CarInfo {
    u8 active;         // offset 0x0
    s32 index;         // offset 0x4
    CarDrawState* draw;  // offset 0x8: the car's draw state in the frame buffer (carmodel InitializeDashboardGauges sets it)
    DState params;     // offset 0xC, the race state, copied from the deity each frame
    CarDef setup;      // offset 0x44, who drives what
};

// carinfo.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

void SetCarSetupType(int idx, s32 type);
void SetCarParamsAndOrder(int idx, const DState* p);
CarInfo* GetCarInfo(int i);
CarInfo* GetCarInfoByIndex(int i);  // the same record without the range check
s32 GetHumanPlayerCount(void);

void InitializeCarInfo(int idx, CarDrawState* draw, const CarDef* setup);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
CarInfo* GetCarInfoByOrder(int i);
void FreeCarInfo(void);
void InitializeCarManager(void);
void SetCarDrawState(int idx, CarDrawState* draw);
#ifdef __cplusplus
}
#endif

#endif
