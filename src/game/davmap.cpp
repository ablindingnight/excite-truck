// Driver/vehicle map: decides which drivers race in which vehicles. The
// players come first, then randomly shuffled AI drivers, vehicles and body colours, optionally
// overridden by the track's "force_chassis" or an event's explicit "vehicle_map". The "DAVMap" /
// "davmap:" messages give the name.
// Built by gamedo's SetupGameDo (DAVMap::Build) before a race.
// Talks to: driver, carclass, eve, random.
#include <string.h>
#include <stdlib.h>
#include "game/simplearray.h"
#include "game/common.h"
#include "game/driver.h"
#include "game/carclass.h"
#include "game/random.h"
#include "game/swap.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/strcopy.h"
#include "game/davmap.h"
#include "game/gamedb.h"


#define MAX_RACERS 8
#define MAX_LIST 50



typedef FixedSimpleArray<s32, MAX_LIST> IdList;
typedef FixedSimpleArray<u32, MAX_LIST> ColorList;

// Swaps each entry with an entry picked at random by RandomInt(1, count).
template <class T, int N>
void Shuffle(FixedSimpleArray<T, N>* list) {
    for (int i = 0; i < list->count; i++) {
        int j = RandomInt(1, list->count);
        Swap(list->data[i], list->data[j]);
    }
}

s32 gForcedRacers;           // forced racer count
u8 gUseDefaultColors;            // -default_colors
char gForceChassis[0x40];    // forced chassis

// Warns when a player's vehicle has no car class (class 6, which the message calls unclassified).
void CheckVehicleClass(s32 vehicle) {
    const char* chassis = FindVehicle(vehicle)->chassis;

    if (FindCarClassByChassis(chassis) == 6) {
        DebugPrint("DAVMap: WARNING! Player is driving the %s, an unclassified car!", chassis);
    }
}

// Appends a driver and a vehicle; the two lists grow together.
void DAVMap::Add(s32 driver, s32 vehicle) {
    drivers[num_drivers++] = driver;
    vehicles[num_vehicles++] = vehicle;
}

// Always disables the vehicle-based driver color choice in this build.
BOOL UseVehicleColors(void) {
    return 0;
}

// Would assign the vehicle default color to the driver. Both callers skip it because UseVehicleColors returns 0.
void SetDriverColorFromVehicle(s32 driver, s32 vehicle) {
    VehicleInfo* v = FindVehicle(vehicle);

    SetDriverColor(driver, v->colors[v->default_color]);
}

// Starts the map with every player's driver and chosen vehicle.
void AddPlayers(DAVMap* map) {
    int n = GetNumPlayers();

    map->num_drivers = map->num_vehicles = 0;
    for (int i = 0; i < n; i++) {
        DriverInfo* d = GetPlayerDriver(i);
        s32 driver = d->id;
        s32 vehicle = GetVehicle(d->vehicle)->id;

        map->Add(driver, vehicle);
        CheckVehicleClass(vehicle);
        if (UseVehicleColors()) {
            SetDriverColorFromVehicle(driver, vehicle);
        }
    }
}

// Checks the first n IDs for a match for MapHasVehicle and MapHasDriver.
BOOL ListContains(s32 id, s32* list, int n) {
    for (int i = 0; i < n; i++) {
        if (id == list[i]) {
            return 1;
        }
    }
    return 0;
}

// Tests whether the vehicle id occurs among the map's recorded vehicles.
BOOL MapHasVehicle(s32 id, DAVMap* map) {
    return ListContains(id, map->vehicles, map->num_vehicles);
}

// Tests whether the driver id occurs among the map's recorded drivers.
BOOL MapHasDriver(s32 id, DAVMap* map) {
    return ListContains(id, map->drivers, map->num_drivers);
}

// All drivers not already in the map, shuffled.
void CollectDrivers(IdList* list, DAVMap* map) {
    for (int i = 0; i < GetNumDrivers(); i++) {
        s32 id = GetDriver(i)->id;
        if (!MapHasDriver(id, map)) {
            list->Push(id);
        }
    }
    Shuffle(list);
}

// All vehicles that are not already in the map (by id or base) and have none of flags 2, 4 or 8, shuffled.
void CollectVehicles(IdList* list, DAVMap* map) {
    for (int i = 0; i < GetNumVehicles(); i++) {
        VehicleInfo* vehicle = GetVehicle(i);
        s32 id = vehicle->id;
        s32 base = vehicle->base;
        bool extreme = (vehicle->flags & 2) != 0;
        bool magical = (vehicle->flags & 4) != 0;
        bool no_ai = (vehicle->flags & 8) != 0;
        BOOL skip = extreme || magical || no_ai;

        if (!skip && !MapHasVehicle(id, map) && !MapHasVehicle(base, map)) {
            list->Push(id);
        }
    }
    Shuffle(list);
}

// The colors of vehicle 0, minus the colors of the drivers already in the map, shuffled.
void CollectColors(ColorList* list, DAVMap* map) {
    VehicleInfo* vehicle = GetVehicle(0);

    for (int i = 0; i < vehicle->num_colors; i++) {
        *list->Add() = vehicle->colors[i];
    }
    for (int i = 0; i < map->num_drivers; i++) {
        u32 c = FindDriver(map->drivers[i])->color;
        int k = list->Find(c);
        if (k != -1) {
            list->RemoveAt(k);
        }
    }
    Shuffle(list);
}

// Picks n AI racers by walking the three shuffled lists (drivers, vehicles, colors) in step, wrapping with modulo.
void BuildAIMap(DAVMap* map, int n, DAVMap* players) {
    map->num_drivers = map->num_vehicles = 0;
    if (n > 0) {
        IdList drivers;
        CollectDrivers(&drivers, players);
        IdList vehicles;
        CollectVehicles(&vehicles, players);
        ColorList colors;
        CollectColors(&colors, players);
#ifndef __MWERKS__
        // PORT: x86 traps on `% 0` (PPC divw does not); with an empty list the game would read garbage anyway.
        if (drivers.count == 0 || vehicles.count == 0 || colors.count == 0) {
            n = 0;
        }
#endif
        for (int i = 0; i < n; i++) {
            s32 driver = drivers[i % drivers.count];
            s32 vehicle = vehicles[i % vehicles.count];
            u32 color = colors[i % colors.count];

            map->Add(driver, vehicle);
            if (UseVehicleColors()) {
                SetDriverColorFromVehicle(driver, vehicle);
            } else {
                SetListDriverColor(driver, color);
            }
        }
    }
}

// Returns true only when the player count is exactly one.
BOOL IsSinglePlayer(void) {
    return GetNumPlayers() == 1;
}

// Racer count for a track: the forced count (at least the player count) if set; the player count in a multiplayer
// game; in single player the largest driver count among the track's events.
int GetNumRacers(s32 track) {
    if (gForcedRacers != 0) {
        int n = GetNumPlayers();
        return MAX(n, gForcedRacers);
    }
    if (!IsSinglePlayer()) {
        return GetNumPlayers();
    } else {
        int best = 0;
        Track* t = GetTrack(track);

        for (int i = 0; i < t->events; i++) {
            EventInfo* event = FindTrackEvent(track, i);
            if (event->drivers > best) {
                best = event->drivers;
            }
        }
        return best;
    }
}

// If the track's force_chassis (or the command line chassis) is set, every vehicle in the map becomes that chassis.
void DAVMap::ApplyForceChassis(s32 track) {
    const char* chassis = GetTrack(track)->node->GetString("force_chassis", gForceChassis);

    if (chassis != NULL && *chassis != '\0') {
        DebugPrint("davmap: using force_chassis \"%s\"", chassis);
        for (int i = 0; i < num_vehicles; i++) {
            vehicles[i] = FindVehicleNamed(chassis, 0)->id;
        }
    }
}

// If the track has a vehicle_map node, sets vehicles from it: player_vehicle for the players, otherwise carN (N is
// the map slot, from 1) or default_vehicle. A name of "*" leaves the vehicle as it was.
void DAVMap::ApplyVehicleMap(s32 track) {
    ValueNode* node = GetTrack(track)->node->FindChild("vehicle_map");

    if (node != NULL) {
        DebugPrint("davmap: eve contains explicit vehicle map");
        const char* def = node->GetString("default_vehicle", NULL);
        const char* player = node->GetString("player_vehicle", NULL);
        for (int i = 0; i < num_vehicles; i++) {
            BOOL is_player = 0;

            for (int j = 0; j < GetNumPlayers(); j++) {
                if (drivers[i] == GetPlayerDriver(j)->id) {
                    is_player = 1;
                    break;
                }
            }
            if (player != NULL && is_player) {
                if (strcasecmp(player, "*") != 0) {
                    vehicles[i] = FindVehicleNamed(player, 0)->id;
                }
            } else {
                char key[0x20];

                SafeSprintf(key, sizeof(key), "car%d", i + 1);
                const char* name = node->GetString(key, def);
                if (strcasecmp(name, "*") != 0) {
                    vehicles[i] = FindVehicleNamed(name, 0)->id;
                }
            }
        }
    }
}

// Stripped from ET; only its strings remain.
void DumpDAVMap(DAVMap* map) {
    DebugPrint("davmap: map has %d drivers and %d vehicles", map->num_drivers, map->num_vehicles);
    for (int i = 0; i < map->num_drivers; i++) {
        DebugPrint("\tdriver %d) %d (%s)", i, map->drivers[i], FindDriver(map->drivers[i])->name);
    }
    for (int i = 0; i < map->num_vehicles; i++) {
        DebugPrint("\tvehicle %d) %d (%s)", i, map->vehicles[i], FindVehicle(map->vehicles[i])->chassis);
    }
}

// Adds the other map's entries after this one's.
void DAVMap::Append(DAVMap* other) {
    for (int i = 0; i < other->num_drivers; i++) {
        drivers[num_drivers++] = other->drivers[i];
    }
    for (int i = 0; i < other->num_vehicles; i++) {
        vehicles[num_vehicles++] = other->vehicles[i];
    }
}

// Builds the map for a race: the AI racers (filling up to the racer count) first, then the players;
// then the forced chassis and the vehicle map are applied.
void DAVMap::Build(s32 track) {
    DAVMap players;
    DAVMap ai;

    LoadCarClassFile();
    AddPlayers(&players);
    int n = GetNumRacers(track) - players.num_drivers;
    BuildAIMap(&ai, n < 0 ? 0 : n, &players);
    memset(this, 0, sizeof(DAVMap));
    Append(&ai);
    Append(&players);
    ApplyForceChassis(track);
    ApplyVehicleMap(track);
    FreeCarClassFile();
}

// Same rule as GetNumRacers, from one event: in single player at least the player count and the event's driver count.
int GetNumRacersForEve(EventInfo* eve) {
    if (gForcedRacers != 0) {
        int n = GetNumPlayers();
        return MAX(n, gForcedRacers);
    }
    int result;
    if (IsSinglePlayer()) {
        int n = GetNumPlayers();
        result = MAX(n, eve->drivers);
    } else {
        result = GetNumPlayers();
    }
    return result;
}

// Copies the last racer-count entries of src, newest first (src[num - 1 - i]).
void BuildReversedMap(DAVMap* out, s32 event, const DAVMap* src) {
    int n = GetNumRacersForEve(GetEvent(event));

    memset(out, 0, sizeof(DAVMap));
    for (s32 i = 0; i < n; i++) {
        out->drivers[i] = src->drivers[src->num_drivers - 1 - i];
        out->num_drivers++;
        out->vehicles[i] = src->vehicles[src->num_vehicles - 1 - i];
        out->num_vehicles++;
    }
}

// Unused command handler. Parses the racer override with atoi. Zero disables it and player count sets the minimum.
void SetForcedRacers(const char* arg) {
    gForcedRacers = atoi(arg);
}

// Unused command handler. Copies the fallback chassis name into 64 bytes. The track can supply its own name.
void SetForceChassis(const char* arg) {
    SafeStrCopy(gForceChassis, arg, sizeof(gForceChassis));
}

// Unused command handler. Ignores its argument and sets gUseDefaultColors to 1. Nothing reads the flag.
void SetDefaultColors(const char* arg) {
    gUseDefaultColors = 1;
}
