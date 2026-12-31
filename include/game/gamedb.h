#ifndef GAME_GAMEDB_H
#define GAME_GAMEDB_H
// Game database records (events, tracks, unlockables, vehicles, drivers) and lookup getters
// (events/tracks in eve.cpp; vehicles/drivers in driver.cpp).
#include "game/common.h"

#include "game/event.h"

// Entry in gUnlockables with a type, name, point requirement, unlock flag
// and original load order.
struct Unlockable {
    // The schedule entry's "type": CAR (19), RANK (7) or MAX_EXCITE_POINTS (1) in unlock.val, matched ignoring case.
    const char* type;  // offset 0x0
    // The item's "name" in the unlock table (unlocks.cpp); the car lists and unlock checks match by it.
    const char* name;  // offset 0x4
    // The schedule entry's "points": unlocked once the player's points reach it (car points for cars); the sort key.
    s32 points;        // offset 0x8
    u8 unlocked;       // offset 0xC: LoadUnlockables sets 0; nothing else sets it
    // Zero-based order among schedule entries. Equal point costs keep their original order when sorted.
    s32 order;         // offset 0x10
};

// A vehicle (driver.cpp's table).
struct VehicleInfo {
    // Load index stored in packed choices. For colors, extreme vehicles use their base vehicle's index in each slot.
    s32 index;              // offset 0x0
    // Listed vehicles set bit 30 on their index. Player slots use -1000. FindVehicle searches players first.
    s32 id;                 // offset 0x4
    s32 base;               // offset 0x8: twin id (extreme/non-extreme pair, or own id if none)
    // Localized CarName text. CarSlotList::ShowCar skips its first byte and adds the star for an Extreme selection.
    char display_name[0x20];  // offset 0xC
    // Chassis key used for the car resource name. LoadVehicle uppercases its first character after copying it.
    char chassis[0x20];     // offset 0x2C
    // Unread placeholder set to invalid.tex on every vehicle, independently of the localized display name.
    char texture[0x10];     // offset 0x4C
    // Unread decimal vehicle index. Formatting strips the 0x40000000 tag from the generated ID.
    char number[8];         // offset 0x5C
    // Body colors in key order, stopping at the first gap. Missing body_color1 gives DEFAULT_COLOR in slot 0.
    u32 colors[12];         // offset 0x64
    // default_body_color_idx minus one. A negative value makes PickVehicleColor spread choices by vehicle ID and slot.
    s32 default_color;      // offset 0x94
    // LoadVehicle leaves 1 to 12 colors. PickVehicleColor uses this count as the divisor for wrapping the index.
    s32 num_colors;         // offset 0x98
    // Class found from the chassis. Both the garage and roll call return it alongside the selected vehicle ID.
    s32 car_class;              // offset 0x9C
    u32 flags;              // offset 0xA0: 2 extreme, 4 shiny
    // Mask copied to vehicle_groups. Positive group values set bits, negative values clear them and zero ends the list.
    u32 groups;             // offset 0xA4
};

// Driver table entry in gDriverInfoList. Holds identity, rank, vehicle,
// colour and the pointer to the driver's value node.
struct DriverInfo {
    // Zero-based load position used in defname-N. All twelve US dirt drivers omit the name key.
    s32 index;        // offset 0x0
    // Driver number from the table, defaulting to its index. FindDriver checks active player slots before the list.
    s32 id;           // offset 0x4
    // Driver name, at most 63 characters: the list's "name" (else defname-N); Player-N or SetPlayerName for players.
    char name[0x40];  // offset 0x8
    s32 rank;         // offset 0x48 (aiskill adds it to the driver's skill score)
    // Vehicle list index: i % vehicle count for listed drivers (their -1 matches no id); SetPlayer sets a player's.
    s32 vehicle;      // offset 0x4C
    // Paint 0xAARRGGBB (default 0xFF008040); set by race maps, SetPlayer, SetPlayerDriver; cars, icons, setups read it.
    u32 color;        // offset 0x50
    // LoadDriver sets this to -1 in the table. ResetPlayer sets it to zero in player slots. Neither value is read.
    s32 unk54;        // offset 0x54
    ValueNode* node;  // offset 0x58: the driver's settings ("override_skill", ...)
};

DriverInfo* GetDriver(int i);
DriverInfo* FindDriver(s32 id);
VehicleInfo* GetVehicle(int i);
VehicleInfo* FindVehicle(s32 id);
VehicleInfo* FindVehicleNamed(const char* chassis, int n);
EventInfo* GetEvent(int i);
EventInfo* FindTrackEvent(int track, int n);
Unlockable* GetUnlockable(int i);
int GetUnlockableCount(void);
Track* GetTrack(int i);

#endif
