// Car info table (0x801EA4C4-0x801EAB2C): per-slot car setup and driver parameters for up to eight
// cars, plus the race order. Names are guesses apart from the allocation tag.
// Allocation tag "CarMgr::info"; read by the HUD and effects.
// Talks to: cartype; filled from world.cpp each frame (SetCarParamsAndOrder).
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carinfo.h"
#include "game/cartypes.h"

extern "C" {
int IsRemoteCarConnected(int car);
int CarTypeIsReal(u32 type, void* car);
}

void* operator new(size_t size, const char* tag);

// CarSetup, CarParams, CarInfo: game/carinfo.h.
struct CarMgr {
    CarInfo cars[8];  // offset 0x0
    s32 count;        // offset 0x5E0
    s32 humans;       // offset 0x5E4
    s32 order[8];     // offset 0x5E8
};

static inline int IsRemote(int car, s32 type) {
    int r = 0;
    if (type == kCarRemote && IsRemoteCarConnected(car)) {
        r = 1;
    }
    return r;
}

static inline int IsDriven(int car, s32 type) {
    int r = 1;
    if (type != kCarPlayer && !IsRemote(car, type)) {
        r = 0;
    }
    return r;
}

CarMgr* gCarManager;
s32 gCarManagerInitialized;

extern "C" {

void InitializeCarManager(void) {
    gCarManagerInitialized = 1;
    gCarManager = new ("CarMgr::info") CarMgr;
    memset(gCarManager, 0, sizeof(CarMgr));
    for (int i = 0; i < 8; i++) {
        gCarManager->order[i] = i;
    }
}

void FreeCarInfo(void) {
    delete gCarManager;
    gCarManager = 0;
    gCarManagerInitialized = 0;
}

void InitializeCarInfo(int idx, CarDrawState* draw, const CarSetup* setup) {
    CarInfo* car_info = &gCarManager->cars[idx];
    s32 type = setup->type;
    car_info->setup = *setup;
    car_info->active = IsDriven(idx, type);
    car_info->draw = draw;
    car_info->index = idx;
    if (idx >= gCarManager->count) {
        gCarManager->count = idx + 1;
    }
    if (CarTypeIsReal(setup->type, 0) && idx >= gCarManager->humans) {
        gCarManager->humans = idx + 1;
    }
}

s32 GetHumanPlayerCount(void) { return gCarManager->humans; }

CarInfo* GetCarInfo(int i) { return &gCarManager->cars[i]; }

CarInfo* GetCarInfoByOrder(int i) { return &gCarManager->cars[gCarManager->order[i]]; }

CarInfo* GetCarInfoByIndex(int i) { return &gCarManager->cars[i]; }

void SetCarParamsAndOrder(int idx, const CarParams* p) {
    gCarManager->cars[idx].params = *p;
    int pos = p->pos - 1;
    if (pos < 0) {
        pos = gCarManager->count - 1;
    }
    if (gCarManager->count - 1 < pos) {
        pos = gCarManager->count - 1;
    }
    gCarManager->order[pos] = idx;
}

void SetCarSetupType(int idx, s32 type) {
    CarInfo* car_info = &gCarManager->cars[idx];
    car_info->setup.type = type;
    car_info->active = IsDriven(idx, type);
}

void SetCarDrawState(int idx, CarDrawState* draw) { gCarManager->cars[idx].draw = draw; }

}  // extern "C"
