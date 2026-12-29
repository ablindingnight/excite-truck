#ifndef GAME_DAVMAP_H
#define GAME_DAVMAP_H
// A driver-and-vehicle map (davmap.cpp): assigns drivers and vehicles to race slots.
#include "game/raceopts.h"
#include "game/common.h"

// Parallel lists of driver and vehicle IDs selected for one race (davmap.cpp).
class DAVMap {
public:
    void Add(s32 driver, s32 vehicle);
    void Append(DAVMap* other);
    void ApplyForceChassis(s32 track);
    void ApplyVehicleMap(s32 track);
    void Build(s32 track);

    // Number of driver IDs in use. Build subtracts the player count from the racer count to decide how many AI drivers
    // to add.
    s32 num_drivers;   // offset 0x0
    // Build appends AI driver IDs before player IDs. BuildReversedMap takes the requested number from the end, last
    // first.
    s32 drivers[kRaceCarSlots];    // offset 0x4
    // FillCarsFromDavMap sets the race car count from this vehicle count.
    s32 num_vehicles;  // offset 0x24
    // Build can replace the appended vehicle IDs first with a forced chassis and then with the vehicle map.
    s32 vehicles[kRaceCarSlots];   // offset 0x28
};

void BuildReversedMap(DAVMap* out, s32 event, const DAVMap* src);
void SetForcedRacers(const char* arg);
void SetForceChassis(const char* arg);
void SetDefaultColors(const char* arg);

#endif
