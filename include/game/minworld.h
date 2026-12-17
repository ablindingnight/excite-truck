#ifndef GAME_MINWORLD_H
#define GAME_MINWORLD_H

struct CarSetup;
// The menu's small driving world (minworld.cpp) and what it hands to the car viewer (caruimod.cpp). Names unproven.
#include "game/common.h"
#include "game/gvec4.h"

// The pose a car is shown in: its frame, wheel heights and wheel spin (0x78).
struct MinWorldSlot {
    MinWorldSlot(void) {}
    ValMatrix frame;  // offset 0x0
    u8 valid;              // offset 0x30
    ValVec3 model_offset;           // offset 0x34
    f32 wheelY[4];         // offset 0x40
    GVec4 spin;            // offset 0x50
    ValVec3 vel;           // offset 0x60
    ValVec3 avel;          // offset 0x6C
};

extern "C" {
void GetMinWorldSlot(int i, MinWorldSlot* out);
}

#ifdef __cplusplus
extern "C" {
#endif
void SetupMinWorldCar(int i, const CarSetup* car);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void CreateMinWorldCar(void);
void ReleaseMinWorld(void);
void ShutdownMinWorld(void);
void UpdateMinWorld(f32 dt);
#ifdef __cplusplus
}
#endif

#endif
