#ifndef GAME_CARINFO_H
#define GAME_CARINFO_H

#include "game/common.h"

struct CarDrawState;  // game/carbody.h

// carinfo.cpp's per-slot car record (0xBC; GetCarInfo returns one of the eight). Names are guesses; draw, lap, state,
// driver and slot come from the units that read them.

struct CarSetup {
    CarSetup(void) {}
    s32 type;        // offset 0x0
    char name[0x20];   // offset 0x4
    char model[0x20];  // offset 0x24
    char paint[0x20];  // offset 0x44
    u32 x64;         // offset 0x64
    u32 driver;      // offset 0x68
    s32 vehicle_id;         // offset 0x6C
    u8 slot;         // offset 0x70
    u32 flags;       // offset 0x74 (efxman passes it to LoadEffectFile)
};

struct CarParams {
    CarParams(void) {}
    u32 flags;  // offset 0x0
    s32 pos;  // offset 0x4
    u32 x8;   // offset 0x8
    f32 xC;   // offset 0xC
    s32 lap;  // offset 0x10
    f32 lapTime;  // offset 0x14
    f32 best;  // offset 0x18: best lap
    f32 last;  // offset 0x1C: last lap
    f32 x20;  // offset 0x20
    s32 state;  // offset 0x24
    u8 impaired;  // offset 0x28
    f32 x2C;  // offset 0x2C
    u32 x30;  // offset 0x30
    u32 x34;  // offset 0x34
};

struct CarInfo {
    u8 active;         // offset 0x0
    s32 index;         // offset 0x4
    CarDrawState* draw;  // offset 0x8: the car's draw state in the frame buffer (carmodel InitializeDashboardGauges sets it)
    CarParams params;  // offset 0xC
    CarSetup setup;    // offset 0x44
};

// carinfo.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

CarInfo* GetCarInfo(int i);
CarInfo* GetCarInfoByIndex(int i);  // the same record without the range check
s32 GetHumanPlayerCount(void);

#ifdef __cplusplus
}
#endif

#endif
