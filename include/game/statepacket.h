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
    // The last player update supplies the shared lap snapshot. The unused packet reader would take the earlier lap.
    s32 lap;                 // offset 0x4
    // Driven wheel speed from the last player update. Only the unused packet path blends decoded speeds.
    f32 driven_wheel_speed;  // offset 0x8
    // Always zero from GetBounceX. Only disabled packet playback would blend horizontal bounce samples.
    f32 bounce_x;            // offset 0xC
    // The Z bounce getter returns zero, so the shared stats copy carries no fore-aft bounce. Packet blending is unused.
    f32 bounce_z;            // offset 0x10
};

// phystask.cpp allocates this as "PhysMessage". world.cpp draws from the newest packet delivered by
// PackPhysicsState and PhysicsGetStatePacked. It holds the views, racers, race progress, stats, morph
// weights, message and event queues and the draw states of physics objects.
struct StatePacket {
    f32 time;                  // offset 0x0: world clock
    // One CamView per world view slot: the camera pose, projection and what it follows, for drawing the world.
    CamView views[kWorldViewSlots];          // offset 0x4
    s32 cams[kWorldViewSlots];               // offset 0x384: the car of each view
    // Views this frame: the player view count in a race (recording is on in every race), else 1: in a replay, a
    // single-view camera mode or packet playback. Loops use it.
    s32 numViews;              // offset 0x394
    // Snapshot of the physics message serial. A change resets world state before animation and car updates.
    s32 serial;                // offset 0x398
    // FillDeityStatus writes the time left, -1 before the start time is set and zero once racing. No game code reads
    // it.
    s32 countdown;             // offset 0x39C
    // The world copies each real slot unchanged. Place minus one indexes the order table, defaulting to the last slot.
    DState racers[kRaceCarSlots];          // offset 0x3A0
    RaceProgress progress;     // offset 0x560 (GetRaceProgress)
    // An unread copy of the last player update's lap, driven wheel speed and bounce, shared across views.
    PhysStats stats;           // offset 0x57C
    u8 pad590[0xDB0 - 0x590];
    s32 fade;                  // offset 0xDB0: the screen fade (GetWorldFadeAlpha)
    // All 75 physics weights are installed before drawing each world view, even before the arena-over view test.
    f32 morph_weights[75];     // offset 0xDB4
    // Message queue, the last physics tick's only (each tick clears it): dispatched after effects and track models
    // update, immediately before the separate event queue.
    EventQueue msgs;           // offset 0xEE0
    // Packing clears the source size immediately after copying. The world dispatches these events before updating wind.
    EventQueue events;         // offset 0x1EE4
    // Start of the variable-size draw state area. Physics objects fill it and world animation objects read from it.
    u8 phobs[1];               // offset 0x2EE8
};

void FillDamageInfo(StatePacket* race);
PhysStats* GetPhysStats(void);
void FillTrailerDamageEntries(StatePacket* damage_entries);

#endif
