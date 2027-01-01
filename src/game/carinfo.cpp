// Keeps each truck's setup and race progress for standings, results, effects and awards.
// Race setup makes room for eight trucks in setup order. Each truck keeps its original number
// in the setup list even as it changes place. Dashboard setup connects the record to the truck's drawing data.
// Player and computer trucks both count toward the standings. The game marks only player trucks for awards checks.
// Each world update, including during replay, copies each racer's place, score, time and lap from physics.
// The game also lists trucks by place. An invalid place uses the last entry without changing the
// truck's reported place. If two trucks claim the same entry, the game lists the later truck in setup
// order there. Entries that no truck claims keep their previous values.
// A physics restart keeps the table. Leaving the race frees it.
// Talks to: world, carmodel, cartype, phystask, racing, overlay, efxman, awards, recordmgr, trackmap, cartags.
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
    // Truck records in setup order.
    CarInfo cars[kRaceCarSlots];  // offset 0x0
    // Number of trucks set up. An invalid place uses the last entry in the standings list.
    s32 count;        // offset 0x5E0
    // How far down the setup list to copy race progress, up to and including the last racer.
    s32 realSlots;    // offset 0x5E4
    // Truck number in setup order for each place, starting with first. Invalid places share the last entry.
    s32 order[kRaceCarSlots];     // offset 0x5E8
};

// Checks for a remote driver. No remote truck enters a race.
// Unused: for a remote driver the game would also check for a connection and always find none.
static inline int IsRemote(int car, s32 type) {
    return type == kCarRemote && IsRemoteCarConnected(car);
}

// Marks player trucks for awards checks and camera selection.
// Unused: a remote driver would need a connection to qualify, and the connection check always fails.
static inline int IsDriven(int car, s32 type) {
    int r = 1;
    if (type != kCarPlayer && !IsRemote(car, type)) {
        r = 0;
    }
    return r;
}

CarMgr* gCarManager;
s32 gCarManagerInitialized;

// Clears the new table and starts the place list in setup order.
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

// Copies the truck setup, records the truck number and checks for a player driver.
// The link to drawing data starts empty. Dashboard setup fills it in later.
// Extends the setup list through this truck if needed. Extends the racing list only for a racing truck.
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

// Counts from the start of the setup list through the last racer, including computer opponents.
s32 GetRealCarSlotCount(void) { return gCarManager->realSlots; }

// Finds a truck by setup order regardless of place or driver.
CarInfo* GetCarInfo(int i) { return &gCarManager->cars[i]; }

// The car in position i of the race order (position 0 is first place).
CarInfo* GetCarInfoByOrder(int i) { return &gCarManager->cars[gCarManager->order[i]]; }

// Lets the effects update and the finish and intro checks read a car by index without going through race order.
CarInfo* GetCarInfoByIndex(int i) { return &gCarManager->cars[i]; }

// Copies progress and lists the truck under its reported place, starting with first place.
// A place before first or beyond the last truck uses the last entry. Each new entry replaces the previous one.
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

// Unused: no controller swap is queued. A swap would change the driver type and repeat the player check.
void SetCarSetupType(int idx, s32 type) {
    CarInfo* car_info = &gCarManager->cars[idx];
    car_info->setup.type = type;
    car_info->active = IsDriven(idx, type);
}

// Shares the model's draw state with the car record by storing a pointer into the supplied buffer.
void SetCarDrawState(int idx, CarDrawState* draw) { gCarManager->cars[idx].draw = draw; }
