// Drivers and vehicles (0x80016354-0x8001786C): the DriverInfoList / VehicleInfoList built from
// dirt.val, the four player slots, and the per-profile vehicle body colours registered with the
// ident system as 'Drvr'. Names are guesses except where the messages give them.
// Talks to: ident (profiles), carclass, locale, eve; read by davmap, the menus and the AI.
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "game/common.h"
#include "game/driver.h"
#include "game/carclass.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/gamedb.h"


void* operator new[](size_t size, const char* tag);
typedef void (*IdentFieldClear)(void);
void IdentRegisterField(s32 a, s32 b, void** ptr, u32 size, IdentFieldClear clear);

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

struct PlayerLook {
    u8 unk0;  // offset 0x0
    f32 speed_limiter_offset;  // offset 0x4
    f32 boost_duration_factor;  // offset 0x8
    f32 boost_top_speed;  // offset 0xC
    f32 boost_heat_factor;  // offset 0x10
    f32 boost_strength_factor;  // offset 0x14
    f32 engine_power_factor;  // offset 0x18
    f32 f1C;  // offset 0x1C
    f32 torque_rpm_factor;  // offset 0x20
    f32 power_rpm_factor;  // offset 0x24
    f32 mass_factor;  // offset 0x28
    f32 f2C;  // offset 0x2C
    f32 f30;  // offset 0x30
    f32 f34;  // offset 0x34
    f32 tire_slip_factor;  // offset 0x38
    f32 f3C;  // offset 0x3C
    f32 f40;  // offset 0x40
    f32 f44;  // offset 0x44
    f32 f48;  // offset 0x48
    f32 f4C;  // offset 0x4C
    f32 damage_tweak;  // offset 0x50
    f32 environment_damage_factor;  // offset 0x54
    f32 f58;  // offset 0x58
    f32 f5C;  // offset 0x5C
    f32 f60;  // offset 0x60
};

struct PlayerLookSlot {
    u8 valid;         // offset 0x0
    PlayerLook look;  // offset 0x4
};

struct PlayerUnk8 {
    u8 valid;
    u8 pad[7];
};

extern "C" void SetDefaultPlayerLook(PlayerLook* look);

#define COPY_STRING(dst_, src_, size_)                  \
    {                                                   \
        const char* src = (src_);                       \
        int n = (size_);                                \
        char* dst = (dst_);                             \
        while ((*dst++ = *src++) != '\0') {             \
            if (--n <= 0) {                             \
                dst[-1] = '\0';                         \
                break;                                  \
            }                                           \
        }                                               \
    }

DriverInfo gPlayerDrivers[MAX_PLAYERS];
VehicleInfo gPlayerVehicles[MAX_PLAYERS];
PlayerUnk8 lbl_80357C00[MAX_PLAYERS];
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

DriverInfo* GetDriver(int i) {
    return &gDriverInfoList[i];
}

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

int GetNumDrivers(void) {
    return gDriverCount;
}

VehicleInfo* GetVehicle(int i) {
    if (i < gVehicleCount) {
        return &gVehicleInfoList[i];
    }
    return &gPlayerVehicles[i - gVehicleCount];
}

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

int GetNumVehicles(void) {
    return gVehicleCount;
}

VehicleInfo* GetDriverVehicle(s32 id) {
    return GetVehicle(FindDriver(id)->vehicle);
}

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

const char* GetBaseChassisName(const char* chassis) {
    VehicleInfo* vehicle = FindVehicleNamed(chassis, 0);

    if (vehicle->flags & VEHICLE_EXTREME) {
        vehicle = FindVehicle(vehicle->base);
    }
    return vehicle->chassis;
}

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

DriverInfo* GetPlayerDriver(int slot) {
    return &gPlayerDrivers[slot];
}

VehicleInfo* GetPlayerVehicle(int slot) {
    return GetVehicle(GetPlayerDriver(slot)->vehicle);
}

int GetNumPlayers(void) {
    return gNumPlayers;
}

void SetNumPlayers(int n) {
    gNumPlayers = n;
}

int IsPlayerDriver(s32 id, int slot) {
    if (slot < gNumPlayers && id == gPlayerDrivers[slot].id) {
        return 1;
    }
    return 0;
}

void SetPlayerDriver(s32 id, int slot) {
    DriverInfo* src = FindDriver(id);
    DriverInfo* player_driver = &gPlayerDrivers[slot];

    player_driver->id = id;
    player_driver->vehicle = src->vehicle;
    player_driver->color = src->color;
    gPlayerVehicles[slot].id = PLAYER_ID;
}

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

void SetListDriverColor(s32 id, u32 color) {
    int i;

    for (i = 0; i < gDriverCount; i++) {
        if (id == gDriverInfoList[i].id) {
            gDriverInfoList[i].color = color;
            return;
        }
    }
}

void SetPlayer(int slot, s32 id, s32 vehicle, u32 color) {
    gPlayerDrivers[slot].id = id;
    gPlayerDrivers[slot].vehicle = FindVehicle(vehicle)->index;
    gPlayerDrivers[slot].color = color;
    gPlayerVehicles[slot].id = PLAYER_ID;
}

void SetPlayerName(const char* name, int slot) {
    COPY_STRING(gPlayerDrivers[slot].name, name, sizeof(gPlayerDrivers[slot].name));
}

void ClearPlayer(int slot) {
    ResetPlayer(slot);
}

void GetPlayerLook(PlayerLook* out, s32 vehicle) {
    int found = -1;
    int i;

    for (i = 0; i < gNumPlayers && found == -1; i++) {
        if (vehicle == GetVehicle(GetPlayerDriver(i)->vehicle)->id) {
            found = i;
        }
    }
    if (found != -1 && gPlayerLooks[found].valid) {
        *out = gPlayerLooks[found].look;
    } else {
        SetDefaultPlayerLook(out);
    }
}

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

void LoadDriver(ValueNode* node) {
    DriverInfo* driver = &gDriverInfoList[gDriverCount];
    s32 id;
    const char* name;

    driver->node = node;
    driver->index = gDriverCount;
    id = node->GetInt("number", gDriverCount);
    name = node->GetString("name", NULL);
    if (name != NULL) {
        COPY_STRING(driver->name, name, sizeof(driver->name));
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
    COPY_STRING(vehicle->chassis, node->GetValue("chassis"), sizeof(vehicle->chassis));
    vehicle->chassis[0] = toupper(vehicle->chassis[0]);
    extreme = node->GetBool("is_extreme_car", 0);
    magical = node->GetBool("is_magical_car", 0);
    no_ai = node->GetBool("no_ai", 0);
    base_name = NULL;
    if (extreme) {
        char base[0x40];
        char* suffix;

        vehicle->base = 0;
        COPY_STRING(base, vehicle->chassis, sizeof(base));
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
    COPY_STRING(vehicle->display_name, node->GetString("display_name", base_name != NULL ? base_name : vehicle->chassis),
                sizeof(vehicle->display_name));
    COPY_STRING(vehicle->texture, "invalid.tex", sizeof(vehicle->texture));
    {
        char key[0x40];
        SafeSprintf(key, sizeof(key), "CarName:%s", vehicle->display_name);
        COPY_STRING(vehicle->display_name, GetLocalizedString(key), sizeof(vehicle->display_name));
    }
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

void ResetPlayer(int slot) {
    memset(&gPlayerDrivers[slot], 0, sizeof(DriverInfo));
    gPlayerDrivers[slot].id = PLAYER_ID;
    SafeSprintf(gPlayerDrivers[slot].name, sizeof(gPlayerDrivers[slot].name), "Player-%d", slot + 1);
    gPlayerDrivers[slot].rank = 1000;
    lbl_80357C00[slot].valid = 0;
    gPlayerLooks[slot].valid = 0;
}

void PickVehicleColor(const VehicleInfo* vehicle, int slot, VehicleColor* out) {
    int color_index;

    memset(out, 0, sizeof(VehicleColor));
    color_index = vehicle->default_color;
    out->unk8 = 0;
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
