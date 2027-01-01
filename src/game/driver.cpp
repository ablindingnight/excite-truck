// At application startup dirt.val supplies 12 drivers and 40 vehicles, including 19 extreme variants.
// The drivers name no vehicle there, so each one starts with the vehicle at the same list position.
// Race setup can then choose a different vehicle.
// GetDriver and GetVehicle take indices. GetVehicle numbers the player vehicles after the list.
// FindDriver and FindVehicle search active player slots by ID before searching the lists.
// On a miss FindDriver returns player slot zero's driver and FindVehicle returns the first listed vehicle.
// FindVehicleNamed counts matching chassis names from zero, ignoring case, and falls back to the
// first listed vehicle. An extreme chassis must follow its base in the file. Each links to the other.
// The four player slots are separate from profiles. Each profile saves paint choices for four players,
// and selecting a profile switches to its choices. Clearing a profile restores the default body and trim.
// An extreme vehicle shares its base vehicle's paint choice. The garage and Versus menus can change them.
// Unused: the second driver table and stored player looks. GetPlayerLook supplies the default look.
// Application shutdown releases the lists and dirt.val.
// Talks to: app, ident, carclass, locale, davmap, garage, mroll, gamedo, carbody.
#include "game/ident.h"
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "game/common.h"
#include "game/playerlook.h"
#include "game/driver.h"
#include "game/carclass.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/gamedb.h"

typedef void (*IdentFieldClear)(void);

#define MAX_DRIVERS 50
#define MAX_VEHICLES 50
#define MAX_PLAYERS 4
#define MAX_BODY_COLORS 12
#define PLAYER_ID -1000
#define DEFAULT_COLOR 0xFF008040

#define VEHICLE_TRAILER 1
#define VEHICLE_EXTREME 2
#define VEHICLE_MAGICAL 4
#define VEHICLE_NO_AI 8

#include "game/vehcolor.h"
#include "game/strcopy.h"

struct PlayerLookSlot {
    // Nothing sets it (only ResetPlayer's 0), so GetPlayerLook always gives the default look.
    u8 valid;         // offset 0x0
    PlayerLook look;  // offset 0x4
};

struct PlayerUnk8 {
    // Set to 0 by ResetPlayer and never read.
    u8 valid;
    u8 pad[7];
};

void SetDefaultPlayerLook(PlayerLook* p);

DriverInfo gPlayerDrivers[MAX_PLAYERS];
VehicleInfo gPlayerVehicles[MAX_PLAYERS];
PlayerUnk8 lbl_80357C00[MAX_PLAYERS];  // written, never read
PlayerLookSlot gPlayerLooks[MAX_PLAYERS];

ValueTable* gDirtTable;
ValueTable* gDriverTable;
DriverInfo* gDriverInfoList;
VehicleInfo* gVehicleInfoList;
VehicleColor* gVehicleColors;
s32 gDriverCount;
s32 gVehicleCount;
s32 gNumPlayers;

void LoadDriverLists(void);
void ResetPlayer(int slot);
void ResetVehicleColors(void);
void CheckDuplicateNumbers(void);
void LoadDriverList(ValueTable* table);
void LoadDriver(ValueNode* node);
void LoadVehicle(ValueNode* node);
void PickVehicleColor(const VehicleInfo* vehicle, int slot, VehicleColor* out);

// Stripped from ET; only its strings remain.
void GetDriverResPath(char* buf, u32 size) {
    SafeSprintf(buf, size, "*ct.res/");
}

// Load dirt.val, build the driver and vehicle lists (50 each at most), clear the four player slots, and hand
// the per-profile body colors to the ident system as the 'Drvr' field.
void DriverInit(void) {
    int i;

    gDirtTable = LoadValueTable("dirt.val");
    gDriverInfoList = new ("DriverInfoList") DriverInfo[MAX_DRIVERS];
    gVehicleInfoList = new ("VehicleInfoList") VehicleInfo[MAX_VEHICLES];
    LoadDriverLists();
    gNumPlayers = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        ResetPlayer(i);
    }
    IdentRegisterField('Drvr', 1, (void**)&gVehicleColors, sizeof(VehicleColor) * MAX_PLAYERS * MAX_VEHICLES,
                       ResetVehicleColors);
}

// Frees the vehicle and driver lists and the dirt and driver tables.
void DriverShutdown(void) {
    gVehicleCount = 0;
    delete[] gVehicleInfoList;
    gVehicleInfoList = NULL;
    gDriverCount = 0;
    delete[] gDriverInfoList;
    gDriverInfoList = NULL;
    if (gDirtTable != NULL) {
        FreeValueTable(gDirtTable);
        gDirtTable = NULL;
    }
    if (gDriverTable != NULL) {
        FreeValueTable(gDriverTable);
        gDriverTable = NULL;
    }
}

// Returns the driver table entry at the supplied index without checking bounds.
DriverInfo* GetDriver(int i) {
    return &gDriverInfoList[i];
}

// Look a driver up by number: the active player slots first, then the loaded list; an unknown id gives player slot 0.
DriverInfo* FindDriver(s32 id) {
    int i;

    for (i = 0; i < gNumPlayers; i++) {
        if (id == gPlayerDrivers[i].id) {
            return &gPlayerDrivers[i];
        }
    }
    for (i = 0; i < gDriverCount; i++) {
        if (id == gDriverInfoList[i].id) {
            return &gDriverInfoList[i];
        }
    }
    return &gPlayerDrivers[0];
}

// Returns the current number of entries in the driver table.
int GetNumDrivers(void) {
    return gDriverCount;
}

// List vehicles come first; indices past the end reach the player slots' own vehicles.
VehicleInfo* GetVehicle(int i) {
    if (i < gVehicleCount) {
        return &gVehicleInfoList[i];
    }
    return &gPlayerVehicles[i - gVehicleCount];
}

// Look a vehicle up by id in the player slots, then the list; an unknown id gives the first list entry.
VehicleInfo* FindVehicle(s32 id) {
    int i;

    for (i = 0; i < gNumPlayers; i++) {
        if (id == gPlayerVehicles[i].id) {
            return &gPlayerVehicles[i];
        }
    }
    for (i = 0; i < gVehicleCount; i++) {
        if (id == gVehicleInfoList[i].id) {
            return &gVehicleInfoList[i];
        }
    }
    return &gVehicleInfoList[0];
}

// Returns the number of vehicles in the table, excluding the separate player vehicles.
int GetNumVehicles(void) {
    return gVehicleCount;
}

// Searches players before other drivers, falls back to player zero and uses that driver's vehicle index.
VehicleInfo* GetDriverVehicle(s32 id) {
    return GetVehicle(FindDriver(id)->vehicle);
}

// Count full chassis names ignoring case. An extreme chassis counts under its own name, separate from its base.
int CountVehiclesNamed(const char* chassis) {
    int count = 0;
    int i;

    for (i = 0; i < gVehicleCount; i++) {
        if (strcasecmp(gVehicleInfoList[i].chassis, chassis) == 0) {
            count++;
        }
    }
    return count;
}

// The n-th vehicle (counting from 0) with that chassis name, ignoring case; the first vehicle when there is none.
VehicleInfo* FindVehicleNamed(const char* chassis, int n) {
    int k = 0;
    int i;

    for (i = 0; i < gVehicleCount; i++) {
        if (strcasecmp(gVehicleInfoList[i].chassis, chassis) == 0) {
            if (k == n) {
                return &gVehicleInfoList[i];
            }
            k++;
        }
    }
    return &gVehicleInfoList[0];
}

// The chassis name of the non-extreme version of a vehicle (the name itself when it is not extreme).
const char* GetBaseChassisName(const char* chassis) {
    VehicleInfo* vehicle = FindVehicleNamed(chassis, 0);

    if (vehicle->flags & VEHICLE_EXTREME) {
        vehicle = FindVehicle(vehicle->base);
    }
    return vehicle->chassis;
}

// The n-th vehicle whose flags include every bit of mask; the first list entry when there is none.
VehicleInfo* FindVehicleByFlags(u32 mask, int n) {
    int k = 0;
    int i;

    for (i = 0; i < gVehicleCount; i++) {
        if (mask == (mask & gVehicleInfoList[i].flags)) {
            if (k == n) {
                return &gVehicleInfoList[i];
            }
            k++;
        }
    }
    return &gVehicleInfoList[0];
}

// Returns the player slot's driver record without checking the slot.
DriverInfo* GetPlayerDriver(int slot) {
    return &gPlayerDrivers[slot];
}

// Looks up the vehicle by the index stored in the player slot's driver record.
VehicleInfo* GetPlayerVehicle(int slot) {
    return GetVehicle(GetPlayerDriver(slot)->vehicle);
}

// Returns the current player count used by the driver and vehicle searches.
int GetNumPlayers(void) {
    return gNumPlayers;
}

// Stores the player count without checking its range.
void SetNumPlayers(int n) {
    gNumPlayers = n;
}

// Whether the driver id is the one chosen by player slot (false for a slot beyond the player count).
int IsPlayerDriver(s32 id, int slot) {
    if (slot < gNumPlayers && id == gPlayerDrivers[slot].id) {
        return 1;
    }
    return 0;
}

// Make the slot a copy of a listed driver (vehicle and color); the slot's vehicle entry is marked as the player's.
void SetPlayerDriver(s32 id, int slot) {
    DriverInfo* src = FindDriver(id);
    DriverInfo* player_driver = &gPlayerDrivers[slot];

    player_driver->id = id;
    player_driver->vehicle = src->vehicle;
    player_driver->color = src->color;
    gPlayerVehicles[slot].id = PLAYER_ID;
}

// Set the color of the driver with this number in the player slots and in the list.
void SetDriverColor(s32 id, u32 color) {
    int i;

    for (i = 0; i < gNumPlayers; i++) {
        if (id == gPlayerDrivers[i].id) {
            gPlayerDrivers[i].color = color;
        }
    }
    for (i = 0; i < gDriverCount; i++) {
        if (id == gDriverInfoList[i].id) {
            gDriverInfoList[i].color = color;
            return;
        }
    }
}

// Sets the colour of the first listed driver with that id.
void SetListDriverColor(s32 id, u32 color) {
    int i;

    for (i = 0; i < gDriverCount; i++) {
        if (id == gDriverInfoList[i].id) {
            gDriverInfoList[i].color = color;
            return;
        }
    }
}

// Fill a player slot from a driver number, a vehicle id (stored as its list index) and a color.
void SetPlayer(int slot, s32 id, s32 vehicle, u32 color) {
    gPlayerDrivers[slot].id = id;
    gPlayerDrivers[slot].vehicle = FindVehicle(vehicle)->index;
    gPlayerDrivers[slot].color = color;
    gPlayerVehicles[slot].id = PLAYER_ID;
}

// Copies the name into the player slot's driver record using the name buffer's capacity.
void SetPlayerName(const char* name, int slot) {
    SafeStrCopy(gPlayerDrivers[slot].name, name, sizeof(gPlayerDrivers[slot].name));
}

// Resets the slot's driver to its defaults and clears both validity flags for that slot.
void ClearPlayer(int slot) {
    ResetPlayer(slot);
}

// Supply the default look. Unused: copying a saved look for the first matching player. None is ever saved.
void GetPlayerLook(PlayerLook* out, s32 vehicleId) {
    int player = -1;
    int i;

    for (i = 0; i < gNumPlayers && player == -1; i++) {
        if (vehicleId == GetVehicle(GetPlayerDriver(i)->vehicle)->id) {
            player = i;
        }
    }
    if (player != -1 && gPlayerLooks[player].valid) {
        *out = gPlayerLooks[player].look;
    } else {
        SetDefaultPlayerLook(out);
    }
}

// The saved body and trim color choice for a vehicle and player slot; an extreme variant shares its base car's.
VehicleColor* GetVehicleColor(VehicleInfo* vehicle, int slot) {
    if (vehicle->flags & VEHICLE_EXTREME) {
        vehicle = FindVehicle(vehicle->base);
    }
    return &gVehicleColors[vehicle->index + slot * MAX_VEHICLES];
}

// Stripped from ET; only its strings remain.
void GetDriverTexName(char* buf, u32 size, const char* name, int n) {
    SafeSprintf(buf, size, "%d", n);
    SafeSprintf(buf, size, "%s%d.tex", name, n);
}

// Read the driver and vehicle tables, then turn each driver's vehicle id into a list index (falling back to
// the driver's list position modulo the vehicle count; the fallback is always taken: LoadDriver sets each driver's
// vehicle to -1 and vehicle ids carry bit 0x40000000), and check that no two numbers repeat.
void LoadDriverLists(void) {
    int i;

    LoadCarClassFile();
    gDriverCount = 0;
    gVehicleCount = 0;
    if (gDirtTable != NULL) {
        LoadDriverList(gDirtTable);
    }
    if (gDriverTable != NULL) {
        LoadDriverList(gDriverTable);
    }
    if (gVehicleCount == 0) {
        GamePanic("driver: No vehicles.");
    }
    for (i = 0; i < gDriverCount; i++) {
        DriverInfo* driver = &gDriverInfoList[i];
        int found = 0;
        int j;

        for (j = 0; j < gVehicleCount; j++) {
            VehicleInfo* v = &gVehicleInfoList[j];
            if (v->id == driver->vehicle) {
                driver->vehicle = j;
                found = 1;
                break;
            }
        }
        if (!found) {
            driver->vehicle = i % gVehicleCount;
        }
    }
    CheckDuplicateNumbers();
    FreeCarClassFile();
}

// Load every "driver" and "vehicle" node of a table.
void LoadDriverList(ValueTable* table) {
    ValueNode* node;
    int i;

    for (i = 0; (node = table->GetChild(i)) != NULL; i++) {
        if (strcasecmp(node->GetName(), "driver") == 0) {
            LoadDriver(node);
        } else if (strcasecmp(node->GetName(), "vehicle") == 0) {
            LoadVehicle(node);
        }
    }
}

// Accepts "0xAARRGGBB" or "r, g, b" (opaque); anything else gives DEFAULT_COLOR.
u32 ParseColor(const char* text) {
    u32 color = DEFAULT_COLOR;

    if (text[0] == '0' && tolower(text[1]) == 'x') {
        u32 value;
        if (sscanf(text + 2, "%x", &value) == 1) {
            color = value;
        }
    } else if (text[0] >= '0' && text[0] <= '9') {
        int r;
        int g;
        int b;
        if (sscanf(text, "%d, %d, %d", &r, &g, &b) == 3) {
            color = ARGB(0xFF, r, g, b);
        }
    }
    return color;
}

// Read a driver: number (default its index), name (default "defname-N"), and rank (default its number).
void LoadDriver(ValueNode* node) {
    DriverInfo* driver = &gDriverInfoList[gDriverCount];
    s32 id;
    const char* name;

    driver->node = node;
    driver->index = gDriverCount;
    id = node->GetInt("number", gDriverCount);
    name = node->GetString("name", NULL);
    if (name != NULL) {
        SafeStrCopy(driver->name, name, sizeof(driver->name));
    } else {
        SafeSprintf(driver->name, sizeof(driver->name), "defname-%d", driver->index);
    }
    driver->id = id;
    driver->unk54 = -1;
    driver->rank = node->GetInt("rank", id);
    driver->vehicle = -1;
    driver->color = DEFAULT_COLOR;
    gDriverCount++;
}

// Read a vehicle. Its id is its index with bit 0x40000000 set; the flags are trailer 1, extreme 2, magical 4, no AI 8.
void LoadVehicle(ValueNode* node) {
    VehicleInfo* vehicle = &gVehicleInfoList[gVehicleCount];
    int extreme;
    int magical;
    int no_ai;
    const char* str;
    int i;
    int j;
    const char* base_name;

    vehicle->index = gVehicleCount;
    vehicle->id = gVehicleCount | 0x40000000;
    SafeStrCopy(vehicle->chassis, node->GetValue("chassis"), sizeof(vehicle->chassis));
    vehicle->chassis[0] = toupper(vehicle->chassis[0]);
    extreme = node->GetBool("is_extreme_car", 0);
    magical = node->GetBool("is_magical_car", 0);
    no_ai = node->GetBool("no_ai", 0);
    base_name = NULL;
    // Link extreme variants ("_e") back to their base chassis in both directions.
    if (extreme) {
        char base[0x40];
        char* suffix;

        vehicle->base = 0;
        SafeStrCopy(base, vehicle->chassis, sizeof(base));
        suffix = strrchr(base, '_');
        if (suffix != NULL) {
            *suffix = '\0';
            for (i = 0; i < gVehicleCount; i++) {
                if (strcasecmp(base, gVehicleInfoList[i].chassis) == 0) {
                    vehicle->base = gVehicleInfoList[i].id;
                    gVehicleInfoList[i].base = vehicle->id;
                    base_name = gVehicleInfoList[i].chassis;
                    break;
                }
            }
            if (vehicle->base == 0) {
                GamePanic("driver: Can't find non-extreme version of %s", vehicle->chassis);
            }
        } else {
            GamePanic("driver: 'Extreme' chassis does not contain '_e'? (%s)", vehicle->chassis);
        }
    } else {
        vehicle->base = vehicle->id;
    }
    // Resolve the localized car name and parse body_color1..N swatches (falling back to DEFAULT_COLOR).
    SafeStrCopy(vehicle->display_name,
                node->GetString("display_name", base_name != NULL ? base_name : vehicle->chassis),
                sizeof(vehicle->display_name));
    SafeStrCopy(vehicle->texture, "invalid.tex", sizeof(vehicle->texture));
    char key[0x40];
    SafeSprintf(key, sizeof(key), "CarName:%s", vehicle->display_name);
    SafeStrCopy(vehicle->display_name, GetLocalizedString(key), sizeof(vehicle->display_name));
    for (vehicle->num_colors = 0; vehicle->num_colors < MAX_BODY_COLORS; vehicle->num_colors++) {
        char key[0x20];
        SafeSprintf(key, sizeof(key), "body_color%d", vehicle->num_colors + 1);
        str = node->GetString(key, NULL);
        if (str != NULL) {
            vehicle->colors[vehicle->num_colors] = ParseColor(str);
        } else {
            if (vehicle->num_colors == 0) {
                vehicle->colors[vehicle->num_colors++] = DEFAULT_COLOR;
            }
            break;
        }
    }
    vehicle->default_color = node->GetInt("default_body_color_idx", 0) - 1;
    vehicle->car_class = FindCarClassByChassis(vehicle->chassis);
    // Build capability flags and toggleable model-group bitmask from group_1..N entries.
    vehicle->flags = 0;
    if (node->GetBool("is_trailer", 0)) {
        vehicle->flags |= VEHICLE_TRAILER;
    }
    if (extreme) {
        vehicle->flags |= VEHICLE_EXTREME;
    }
    if (magical) {
        vehicle->flags |= VEHICLE_MAGICAL;
    }
    if (no_ai) {
        vehicle->flags |= VEHICLE_NO_AI;
    }
    vehicle->groups = 0x0FF807FF;
    for (j = 0;; j++) {
        char key[0x20];
        int group;
        SafeSprintf(key, sizeof(key), "group_%d", j + 1);
        group = node->GetInt(key, 0);
        if (group == 0) {
            break;
        }
        if (group >= 0) {
            vehicle->groups |= 1 << group;
        } else {
            vehicle->groups &= ~(1 << -group);
        }
    }
    SafeSprintf(vehicle->number, sizeof(vehicle->number), "%d", vehicle->id & ~0x40000000);
    gVehicleCount++;
}

// Panic if two drivers or two vehicles share a number.
void CheckDuplicateNumbers(void) {
    int j;
    int i;

    for (i = 0; i < gDriverCount; i++) {
        for (j = i + 1; j < gDriverCount; j++) {
            if (gDriverInfoList[i].id == gDriverInfoList[j].id) {
                GamePanic("driver: Drivers %s and %s have the same number (%d)", gDriverInfoList[i].name,
                            gDriverInfoList[j].name, gDriverInfoList[j].id);
            }
        }
    }
    for (i = 0; i < gVehicleCount; i++) {
        for (j = i + 1; j < gVehicleCount; j++) {
            if (gVehicleInfoList[i].id == gVehicleInfoList[j].id) {
                GamePanic("driver: two vehicles (%s and %s) have the same number (%d)",
                            gVehicleInfoList[i].chassis, gVehicleInfoList[j].chassis, gVehicleInfoList[i].id);
            }
        }
    }
}

// Reset a player slot to a blank driver named "Player-N" with rank 1000.
void ResetPlayer(int slot) {
    memset(&gPlayerDrivers[slot], 0, sizeof(DriverInfo));
    gPlayerDrivers[slot].id = PLAYER_ID;
    SafeSprintf(gPlayerDrivers[slot].name, sizeof(gPlayerDrivers[slot].name), "Player-%d", slot + 1);
    gPlayerDrivers[slot].rank = 1000;
    lbl_80357C00[slot].valid = 0;
    gPlayerLooks[slot].valid = 0;
}

// Default color for a slot: the vehicle's default index plus the slot, else spread over its palette by id.
void PickVehicleColor(const VehicleInfo* vehicle, int slot, VehicleColor* out) {
    int color_index;

    memset(out, 0, sizeof(VehicleColor));
    color_index = vehicle->default_color;
    out->extreme = 0;
    if (color_index >= 0) {
        color_index = (color_index + slot) % vehicle->num_colors;
        out->body = color_index;
        out->trim = color_index;
    } else {
        color_index = (vehicle->id + slot * vehicle->num_colors / 4) % vehicle->num_colors;
        out->body = color_index;
        out->trim = color_index;
    }
}

// Give every non-extreme vehicle its default color for each of the four player slots.
void ResetVehicleColors(void) {
    int i;

    memset(gVehicleColors, 0, sizeof(VehicleColor) * MAX_PLAYERS * MAX_VEHICLES);
    for (i = 0; i < gVehicleCount; i++) {
        VehicleInfo* vehicle = &gVehicleInfoList[i];
        int slot;

        if (!(vehicle->flags & VEHICLE_EXTREME)) {
            for (slot = 0; slot < MAX_PLAYERS; slot++) {
                PickVehicleColor(vehicle, slot, GetVehicleColor(vehicle, slot));
            }
        }
    }
}
