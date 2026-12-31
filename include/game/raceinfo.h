#ifndef GAME_RACEINFO_H
#define GAME_RACEINFO_H

// Active race HUD/overlay state struct (owned by overlay.cpp; read by racing and HUD overlays).
#include "game/common.h"

struct RaceOpts;      // game/raceopts.h
struct RaceProgress;  // game/raceprog.h
struct CarInfo;       // game/carinfo.h
struct CarDrawState;  // game/carbody.h
struct DState;        // game/deity.h

// The current race's overlay info (overlay.cpp's gRaceInfoData, reached through gRaceInfo): the event, its
// progress and the viewed player's car record (racer = GetCarInfo's CarInfo, truck = its draw state, stats = its
// params). One declaration for overlay and racing.
struct RaceInfo {
    // Unread flag cleared at overlay setup. Setting it would require physics mode 2 and multiple real car slots.
    u8 split;             // offset 0x0
    // Set for nonzero physics modes. The lap timer would reserve a row, but no event enables flag 0x40.
    u8 active;            // offset 0x1
    // Physics mode from InitRaceInfo (it sets split and active); only the lap panel reads it, and that never shows.
    s32 mode;             // offset 0x4
    // World race options. All four event types have the arena bit 0x200 and the heat bit 0x80000.
    RaceOpts* event;      // offset 0x8
    // The race's progress (GetRaceProgress, set each overlay draw): laps, the leader's lap, start and race time.
    RaceProgress* info;   // offset 0xC
    // World time (GetWorldTime), taken each overlay draw; the overlay finish timers, prompts and blinking read it.
    f32 time;             // offset 0x10
    // Player count at overlay initialization. Sets the viewport count and bounds the player loops.
    s32 numPlayers;       // offset 0x14
    // View count for this overlay pass. US play has at most two views, so the narrow projection is never selected.
    s32 numViews;         // offset 0x18
    // Player of this overlay pass (SetRaceInfoPlayer); the replay overlay uses 0.
    s32 player;           // offset 0x1C
    // Per-player overlay flags. The intro clears masks 0x87 and 0x600 before drawing the active overlay.
    u32 flags;            // offset 0x20
    // The car the player's view shows (GetViewCar; view 0 in replays); racer and the score boxes go by it.
    s32 view;             // offset 0x24
    // CarInfo for the view car. The overlay takes the truck and stats from it, and racing reads the driver name.
    CarInfo* racer;       // offset 0x28
    // The view car's draw state (racer->draw); the race overlay reads its speed, rpm, heat and race flags.
    CarDrawState* truck;  // offset 0x2C
    // The view car's race state (its CarInfo params): the overlays read lap, times, place, mode, flags, impairment.
    DState* stats;        // offset 0x30
};

extern RaceInfo* gRaceInfo;

#endif
