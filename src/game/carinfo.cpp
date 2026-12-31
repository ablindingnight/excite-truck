// Car info table: per-slot car setup and driver parameters for up to eight
// cars, plus the race order.
// Allocation tag "CarMgr::info"; read by the HUD and effects.
// Talks to: cartype; filled from world.cpp each frame (SetCarParamsAndOrder).
#include "game/raceopts.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carinfo.h"
#include "game/cartypes.h"
#include "game/stub16.h"



// CarInfo: game/carinfo.h.
struct CarMgr {
    // Car records, indexed by slot.
    CarInfo cars[kRaceCarSlots];  // offset 0x0
    // One more than the highest slot set up; used to clamp race positions.
    s32 count;        // offset 0x5E0
    // One more than the highest slot given a real car type.
    s32 realSlots;    // offset 0x5E4
    // Slot at each race position. Place 1 goes first. Nonpositive or out-of-range places map to the last index.
    s32 order[kRaceCarSlots];     // offset 0x5E8
};

// Checks for a connected remote car. The connection stub makes this false in this build.
static inline int IsRemote(int car, s32 type) {
    return type == kCarRemote && IsRemoteCarConnected(car);
}

// Whether the car is a player car (kCarPlayer) or a remote car that IsRemoteCarConnected says is connected.
static inline int IsDriven(int car, s32 type) {
    int r = 1;
    if (type != kCarPlayer && !IsRemote(car, type)) {
        r = 0;
    }
    return r;
}

CarMgr* gCarManager;
s32 gCarManagerInitialized;

// Allocates the table, zeroed, with the race order starting as slot 0, 1, 2, ...
void InitializeCarManager(void) {
    gCarManagerInitialized = 1;
    gCarManager = new ("CarMgr::info") CarMgr;
    memset(gCarManager, 0, sizeof(CarMgr));
    for (int i = 0; i < kRaceCarSlots; i++) {
        gCarManager->order[i] = i;
    }
}

// Deletes the car manager and clears both its global pointer and the initialized flag.
void FreeCarInfo(void) {
    delete gCarManager;
    gCarManager = 0;
    gCarManagerInitialized = 0;
}

// Copies the setup to slot idx and stores the draw pointer, index and driven flag. Raises the slot count
// to idx + 1 if needed. Does the same for realSlots only if CarTypeIsReal accepts the setup type.
void InitializeCarInfo(int idx, CarDrawState* draw, const CarDef* setup) {
    CarInfo* car_info = &gCarManager->cars[idx];
    s32 type = setup->type;
    car_info->setup = *setup;
    car_info->active = IsDriven(idx, type);
    car_info->draw = draw;
    car_info->index = idx;
    if (idx >= gCarManager->count) {
        gCarManager->count = idx + 1;
    }
    if (CarTypeIsReal(setup->type, 0) && idx >= gCarManager->realSlots) {
        gCarManager->realSlots = idx + 1;
    }
}

// One more than the highest slot given a real car type.
s32 GetRealCarSlotCount(void) { return gCarManager->realSlots; }

// Returns the car record at a fixed slot, regardless of current place or whether the car is active.
CarInfo* GetCarInfo(int i) { return &gCarManager->cars[i]; }

// The car in position i of the race order (position 0 is first place).
CarInfo* GetCarInfoByOrder(int i) { return &gCarManager->cars[gCarManager->order[i]]; }

// Lets the effects update and the finish and intro checks read a car by index without going through race order.
CarInfo* GetCarInfoByIndex(int i) { return &gCarManager->cars[i]; }

// Stores the car's race state (DState: place, score, time, lap and more) and puts it in the order position of its place
// (place 1 is position 0); a place below 1 or past the last car goes to the last position.
void SetCarParamsAndOrder(int idx, const DState* p) {
    gCarManager->cars[idx].params = *p;
    int pos = p->place - 1;
    if (pos < 0) {
        pos = gCarManager->count - 1;
    }
    if (gCarManager->count - 1 < pos) {
        pos = gCarManager->count - 1;
    }
    gCarManager->order[pos] = idx;
}

// Changes the car's type and works out again whether it is driven.
void SetCarSetupType(int idx, s32 type) {
    CarInfo* car_info = &gCarManager->cars[idx];
    car_info->setup.type = type;
    car_info->active = IsDriven(idx, type);
}

// Shares the model's draw state with the car record by storing a pointer into the supplied buffer.
void SetCarDrawState(int idx, CarDrawState* draw) { gCarManager->cars[idx].draw = draw; }
