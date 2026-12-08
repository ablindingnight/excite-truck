#ifndef GAME_CAMREC_H
#define GAME_CAMREC_H

#include "game/common.h"

class CarBody;

// The per-player camera record kept by cammgr (four of them) and copied by namedcam.

// A camera pose: rotation then position.
struct CamMat3 {
    f32 m[9];
};

struct CamVec3 {
    f32 v[3];
};

struct CamPose {
    CamPose(void) {}
    CamMat3 rot;  // offset 0x0
    CamVec3 pos;  // offset 0x24
};

// Mount camera timing (plain data; copied word by word).
struct CamMountTime {
    u32 w[4];   // offset 0x0
    f32 start;  // offset 0x10, when the mount last changed
};

// Per-camera flag that a copy-constructed record leaves alone (its copy constructor copies nothing);
// assignment copies it.
struct CamLink {
    CamLink(void) {}
    CamLink(const CamLink&) {}
    u8 b;
};

// The camera before the last switch, for blending away from it.
struct CamPrev {
    f32 start;     // offset 0x0, when the switch happened
    f32 fov;       // offset 0x4
    CamPose pose;  // offset 0x8
};

// Two small state blocks inside the record (camera shake at 0x160, the pulsing field of view at 0x178). Each is a
// class WITH a constructor: retail's copy-construction of a record (cammgr CalculateCameraPose) moves their float members
// with lfs/stfs, while assigning a record (namedcam) moves each block as one run of words. The copy-shape harness
// (FACTS 2026-11-17) shows only a constructor class member does both; plain u32 arrays copied as words in both.
// Their users take the address and pass it on. Names unproven.
struct CamShakeState {
    CamShakeState(void) {}
    u32 a, b, c;  // offset 0x0
    f32 x, y, z;  // offset 0xC
};

struct CamFovPulse {
    CamFovPulse(void) {}
    u32 a, b;  // offset 0x0
    f32 x, y;  // offset 0x8
};

// One player's camera record.
struct CamRec {
    CamRec(void);  // fn_8026A600 (inline definition below)
    s32 w0;             // offset 0x0
    s32 w4;             // offset 0x4
    f32 f8;             // offset 0x8
    f32 fC;             // offset 0xC
    s32 mode;           // offset 0x10
    s32 nextMode;       // offset 0x14
    s32 w18;            // offset 0x18
    s32 w1C;            // offset 0x1C
    s32 target;         // offset 0x20
    s32 nextTarget;     // offset 0x24
    CamVec3 v28;        // offset 0x28
    CamVec3 v34;        // offset 0x34
    CamVec3 eye;        // offset 0x40
    CamVec3 v4C;        // offset 0x4C
    CamPose pose;       // offset 0x58
    CamPose lastPose;   // offset 0x88
    s32 lastFrame;      // offset 0xB8
    f32 fov;            // offset 0xBC
    CamPose carFrame;   // offset 0xC0
    CamPose poseF0;     // offset 0xF0
    CamVec3 vel;        // offset 0x120
    CamVec3 carVel;     // offset 0x12C
    u8 b138;            // offset 0x138
    u8 b139;            // offset 0x139
    f32 f13C;           // offset 0x13C
    CarBody* car;       // offset 0x140
    CarBody* lastCar;   // offset 0x144
    s32 w148;           // offset 0x148
    s32 w14C;           // offset 0x14C (-1 = none)
    s32 w150;           // offset 0x150 (-1 = none)
    f32 f154;           // offset 0x154
    f32 f158;           // offset 0x158
    f32 f15C;           // offset 0x15C
    CamShakeState w160; // offset 0x160
    CamFovPulse w178;   // offset 0x178
    CamLink link;       // offset 0x188
    f32 f18C;           // offset 0x18C
    f32 f190;           // offset 0x190
    f32 f194;           // offset 0x194
    f32 f198;           // offset 0x198
    f32 f19C;           // offset 0x19C
    f32 f1A0;           // offset 0x1A0
    CamPose saved;      // offset 0x1A4, the saved pose (GetCurrentNamedCamPose)
    f32 f1D4;           // offset 0x1D4
    CamMountTime mount; // offset 0x1D8
    s16 h1EC;           // offset 0x1EC
    CamPrev prev;       // offset 0x1F0
};

// PROVISIONAL: original shared constructor definition ownership.
// Inline emission puts the retained constructor after the generated unit initializer.
extern "C" u8* fn_80265DD8(u8* p);
extern "C" u8* fn_80266120(u8* p);
inline CamRec::CamRec(void) {
    fn_80265DD8(reinterpret_cast<u8*>(&w160));
    fn_80266120(reinterpret_cast<u8*>(&w178));
}

#endif
