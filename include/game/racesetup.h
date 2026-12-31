#ifndef GAME_RACESETUP_H
#define GAME_RACESETUP_H
// The race setup (0x3F8; world.cpp keeps the current one, GetWorldRaceSetup): the track, the eight racers and the race
// options (GetWorldRaceOpts returns &opts). CarDef keeps its name: it is in the mangled
// __ct__8CarModelFP5RacerPC6CarDef.
#include "game/common.h"
#include "game/raceopts.h"

// A float kept in a one-member struct (copied as a struct).
struct CarDefF {
    f32 v;  // FillCarDefs sets zero for every car. SetQual uses GetAiQualifyValue for computer cars and -1 otherwise.
};

// One racer of the setup (0x78): who drives what.
struct CarDef {
    // Leaves the racer fields unset. The only local temporary is for a trailer branch no event type enables.
    CarDef(void) {}
    // Original slots start as computer or player. Trailers can replace or extend them. Controller swaps exchange types.
    s32 type;                 // offset 0x0
    // Driver's name from the driver list (63 chars kept); high scores save it, the results times page prints it.
    char driverName[0x40];    // offset 0x4
    // Chassis name used to build the car's physics resource path. Appended trailers take their own vehicle's name.
    char vehicleName[0x20];   // offset 0x44
    CarDefF qualTime;         // offset 0x64: the qualifying time (0 = none)
    // Driver number from the race map; FindDriver finds its name and color, and it marks the player's cars.
    s32 driver;               // offset 0x68
    // Vehicle id from the driver map. Appended trailers replace the temporary id with one selected by vehicle flags.
    s32 vehicle;              // offset 0x6C
    u8 flags;                 // offset 0x70 (low two bits: player)
    // Vehicle mask for model flags and effect loading. The body substitutes 0x0FF807FF for zero in its own flags.
    u32 vehicle_groups;                // offset 0x74
};

struct RaceCars {
    // Per-slot car definitions, including trailers. BeginRaceResults copies only the leading run of real cars.
    CarDef defs[kRaceCarSlots];      // offset 0x0
    // Cars in defs, trailers included: the race map's num_vehicles (1 for a solo race) plus trailers FillCarDefs adds.
    s32 count;           // offset 0x3C0
};

// The setup's data. gameloop copies a setup into a local of this type: the game does not run RaceSetup's
// constructor there.
struct RaceSetupData {
    // Track name, at most 31 characters: the event's own "track" value, else the track's; the .trk files load by it.
    char track[0x20];    // offset 0x0
    // The racers (defs and count); raceload fills them from the event's race map.
    RaceCars cars;       // offset 0x20
    // The event, its type, difficulty, AI level and flags (raceopts.h).
    RaceOpts opts;       // offset 0x3E4
};

struct RaceSetup : RaceSetupData {
    RaceSetup(void);     // world.cpp: zero-fills
};

typedef char RaceSetupSize[sizeof(RaceSetup) == 0x3F8 ? 1 : -1];

#endif
