#ifndef GAME_WORLDSTATE_H
#define GAME_WORLDSTATE_H
#include "game/common.h"
#include "game/raceprog.h"
#include "game/valvec3.h"
// Shared renderer/weather state. Names and original ownership boundaries remain unproven.
// The camera part of a view (0x30).
struct WRot {
    ValVec3 right;  // offset 0x0
    ValVec3 up;     // offset 0xC
    ValVec3 dir;    // offset 0x18
};

struct WCam {
    WRot rot;    // offset 0x0
    ValVec3 pos;    // offset 0x24
};

// One view of the world as the renderer sees it (0xE0).
// Four hit/damage notifications displayed for one view (racing HUD).
struct WorldHitInfo {
    s32 id;
    u8 pad4[4];
    f32 a, b;
    u8 pad10[4];
    s32 type;
};

struct WView {
    WCam cam;      // offset 0x0
    f32 fov;       // offset 0x30
    f32 aspect;    // offset 0x34
    s32 vx;        // offset 0x38
    s32 vy;        // offset 0x3C
    s32 vw;        // offset 0x40
    s32 vh;        // offset 0x44
    f32 nearZ;       // offset 0x48
    f32 farZ;       // offset 0x4C
    f32 rumble;       // offset 0x50
    f32 focus_distance;       // offset 0x54
    u8 pad58[0x60 - 0x58];
    s32 player;    // offset 0x60
    u8 pad64[0x68 - 0x64];
    u32 flags;     // offset 0x68
    u32 button_event_count;       // offset 0x6C
    u32 button_event_id;      // offset 0x70
    WorldHitInfo hits[4]; // offset 0x74
    f32 lightning; // offset 0xD4
    f32 flash;     // offset 0xD8
    f32 ang;       // offset 0xDC
};

struct WorldState {
    f32 time;           // offset 0x0: world clock
    WView views[4];     // offset 0x4
    s32 cams[4];         // offset 0x384
    s32 numViews;        // offset 0x394
    s32 serial;            // offset 0x398
    u8 pad39C[0x3A0 - 0x39C];
    u8 racers[8][0x38];  // offset 0x3A0
    RaceProgress progress; // offset 0x560: the race progress (GetRaceProgress)
    u8 pad574[0xDB0 - 0x574];
    s32 menuState;      // offset 0xDB0: tutorial menu gate            // offset 0xDB0
    f32 morph_weights[75];        // offset 0xDB4
    u8 msgs[0x1004];   // offset 0xEE0
    u8 events[0x1004];  // offset 0x1EE4
    u8 anim[4];          // offset 0x2EE8
};


extern "C" WorldState* GetWorld(void);
#endif
