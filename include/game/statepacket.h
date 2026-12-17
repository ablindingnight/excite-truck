#ifndef GAME_STATEPACKET_H
#define GAME_STATEPACKET_H
#include "game/world.h"
#include "game/raceopts.h"
#include "game/event.h"

#include "game/common.h"
#include "game/deity.h"

// One of four recent hits for a view, written by dmginfo and trailer and read by the racing HUD.
struct WorldHitInfo {
    s32 id;              // offset 0x0
    f32 age;             // offset 0x4
    f32 damage;          // offset 0x8
    f32 display_damage;  // offset 0xC
    f32 amount;          // offset 0x10
    s32 damage_state;    // offset 0x14
};

// One car's slot in the physics state packet (0xE0).
struct CarStateOut {
    u8 pad0[0x60];
    s32 player;  // offset 0x60
    u8 pad64[0x6C - 0x64];
    s32 count;  // offset 0x6C
    u32 id;     // offset 0x70
    WorldHitInfo hits[4];  // offset 0x74
    f32 flashA;  // 0xD4
    f32 flashB;  // 0xD8
    f32 angle;   // 0xDC
};

// What the player's driver reports each frame (playcar's PlayerDriver::Update), kept in the replay too.
struct PhysStats {
    s32 unk0;                // offset 0x0 (always 0)
    s32 lap;                 // offset 0x4
    f32 driven_wheel_speed;  // offset 0x8
    f32 bounce_x;            // offset 0xC
    f32 bounce_z;            // offset 0x10
};

// The physics state packet (phystask.cpp allocates it as "PhysMessage"; PackPhysicsState / PhysicsGetStatePacked hand it
// out): per-car state, the views, stats, forces and the message/event/phob streams. physics.cpp reads fade.
// Names are guesses.
struct StatePacket {
    f32 time;                  // offset 0x0
    CarStateOut cars[kWorldViewSlots];       // offset 0x4
    s32 views[kWorldViewSlots];              // offset 0x384
    s32 nViews;                // offset 0x394
    s32 serial;                // offset 0x398
    s32 countdown;            // 0x39C
    DState race_states[kRaceCarSlots];     // 0x3A0
    s32 leaderLap;            // 0x560
    s32 first;                // 0x564
    s32 laps;                 // 0x568
    f32 green;                // 0x56C
    f32 left;                 // 0x570
    s32 a574;
    s32 a578;
    PhysStats stats;           // offset 0x57C
    u8 pad590[0xDB0 - 0x590];
    s32 fade;                  // offset 0xDB0
    f32 morph_weights[75];            // offset 0xDB4
    EventQueue msgs;           // offset 0xEE0
    EventQueue events;         // offset 0x1EE4
    u8 phobs[1];               // offset 0x2EE8
};

extern "C" {
void FillDamageInfo(StatePacket* race);
PhysStats* GetPhysStats(void);
void FillTrailerDamageEntries(StatePacket* damage_entries);
}

#endif
