#ifndef GAME_RACEOPTS_H
#define GAME_RACEOPTS_H
// The current race's options: the 0x14-byte tail of world.cpp's RaceSetup (at 0x3E4), which GetWorldRaceOpts returns.
#include "game/common.h"

// Only proved race-slot bounds use this limit.
enum RaceCarLimits {
    kRaceCarSlots = 8,
};

// RaceSetupData holds the event, type, difficulty, AI strength and flags here.
struct RaceOpts {
    s32 event;       // offset 0x0: the event (GetEvent index)
    u32 type;        // offset 0x4: the event type (0x180302, 0x180304, ...; bit 0x200 = arena)
    // The run's difficulty level (RunSinglePlayerEvent; 0 after a clear); difficulty, time limits, high scores use it.
    s32 difficulty;  // offset 0x8
    // The AI strength level (aiskill, catchupval). Always 0: RunSinglePlayerEvent, the only race setup, clears it.
    s32 level;       // offset 0xC
    u32 flags;       // offset 0x10: 2 = mirror mode (set by gamedo with "Enabling Mirror Mode!!"; IsMirrorMode)
};

// BeginPhysicsInit copies only the RaceOpts base into gPhysicsRaceOpts. Four bytes follow it in EventDesc.
struct EventDesc : RaceOpts {
    u8 pad14[0x18 - 0x14];
};

EventDesc* GetPhysicsRaceOpts(void);
RaceOpts* GetWorldRaceOpts(void);

#endif
