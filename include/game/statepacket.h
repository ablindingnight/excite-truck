#ifndef GAME_STATEPACKET_H
#define GAME_STATEPACKET_H

// Per-frame player physics/input state packets (used by playcar, physreplay, phystask, gamemode).
#include "game/world.h"
#include "game/raceopts.h"
#include "game/event.h"

#include "game/common.h"
#include "game/camview.h"
#include "game/deity.h"
#include "game/raceprog.h"

// What the player's driver reports each frame (playcar's PlayerDriver::Update), kept in the replay too.
struct PhysStats {
    s32 unk0;                // offset 0x0 (always 0)
    s32 lap;                 // offset 0x4
    f32 driven_wheel_speed;  // offset 0x8
    f32 bounce_x;            // offset 0xC
    f32 bounce_z;            // offset 0x10
};

// The physics state packet (phystask.cpp allocates it as "PhysMessage"; PackPhysicsState / PhysicsGetStatePacked hand it
// out, and world.cpp keeps the newest one as the world that is drawn): the views, the racers, the race's progress, stats,
// morph weights, the message and event queues and the physics objects' draw states.
struct StatePacket {
    f32 time;                  // offset 0x0: world clock
    CamView views[kWorldViewSlots];          // offset 0x4
    s32 cams[kWorldViewSlots];               // offset 0x384: the car of each view
    s32 numViews;              // offset 0x394
    // Snapshot of the physics message serial. A change resets world state before animation and car updates.
    s32 serial;                // offset 0x398
    // FillDeityStatus writes the time left, -1 before the start time is set and zero once racing. No game code reads
    // it.
    s32 countdown;             // offset 0x39C
    DState racers[kRaceCarSlots];          // offset 0x3A0
    RaceProgress progress;     // offset 0x560 (GetRaceProgress)
    PhysStats stats;           // offset 0x57C
    u8 pad590[0xDB0 - 0x590];
    s32 fade;                  // offset 0xDB0: the screen fade (GetWorldFadeAlpha)
    f32 morph_weights[75];     // offset 0xDB4
    EventQueue msgs;           // offset 0xEE0
    EventQueue events;         // offset 0x1EE4
    // Start of the variable-size draw state area. Physics objects fill it and world animation objects read from it.
    u8 phobs[1];               // offset 0x2EE8
};

void FillDamageInfo(StatePacket* race);
PhysStats* GetPhysStats(void);
void FillTrailerDamageEntries(StatePacket* damage_entries);

#endif
