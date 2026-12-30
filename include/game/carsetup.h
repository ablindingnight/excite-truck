#ifndef GAME_CARSETUP_H
#define GAME_CARSETUP_H
// Per-car physics setup and tuning multipliers shared by carsetup, caruimod, and masslist.
#include "game/common.h"
#include "game/valvec3.h"
#include "game/wheelsetup.h"

// A car's physics setup, read from its physics.val (the car body keeps it twice, setupA and setupB).
struct CarSetup {
    f32 mass;             // offset 0x0
    f32 mx;               // offset 0x4
    f32 my;               // offset 0x8
    f32 mz;               // offset 0xC
    // Front track in metres from 60 inches initially or the ftrack value on load. SetScale scales setupB into setupA.
    f32 ftrack;           // offset 0x10
    // Rear track in metres from 60 inches initially or the rtrack value on load. SetScale scales setupB into setupA.
    f32 rtrack;           // offset 0x14
    // Axle spacing in meters. The chassis loader converts inches. SetScale derives it from the saved setup for the
    // wheel anchors.
    f32 wheelbase;        // offset 0x18
    // Front share of the load. The rear uses one minus this value. A half share centers the model offset along z.
    f32 balance;          // offset 0x1C
    f32 collideCmHeight;  // offset 0x20
    // Center of mass height in meters, converted from cm_height in inches. Physics subtracts it from collideCmHeight.
    f32 cmHeight;         // offset 0x24
    f32 airDrag;          // offset 0x28
    // Rear share of drive torque. Each rear wheel gets half this value and each front wheel gets half the remainder.
    f32 torqueBalance;    // offset 0x2C
    // Starts at 4 and takes the drive multiplier. CarGear copies the result from setupA for the final drive.
    f32 finalDrive;       // offset 0x30
    s32 numGears;         // offset 0x34
    // Transmission ratios in g1, g2, ... order. The gearbox copies the first numGears from setupA.
    f32 gears[6];         // offset 0x38
    // Peak torque in newton-meters, converted from torque_max in foot-pounds and scaled by the engine multiplier.
    f32 torqueMax;        // offset 0x50
    // Peak power stored in watts from power_max in horsepower. The curve builder scales it and divides by 746.
    f32 powerMax;         // offset 0x54
    f32 torqueRpm;        // offset 0x58
    f32 powerRpm;         // offset 0x5C
    f32 drag;             // offset 0x60
    f32 redline;          // offset 0x64
    f32 idleSpeed;        // offset 0x68
    f32 ebHeat;           // offset 0x6C
    f32 ebStrength;       // offset 0x70
    // Duration multiplier for both good landing boosts and drive boosts. The jb_time_factor setting defaults to one.
    f32 jbTime;           // offset 0x74
    f32 fsway;            // offset 0x78
    f32 rsway;            // offset 0x7C
    WheelSetup wheels[4];  // offset 0x80
    // Tire grip starts at 1.5 times the clamped chassis value on load. The load curve uses 0.9 times grip.
    f32 grip;             // offset 0x110
    // Tire slip starts at twice the chassis value on load. The load curve uses a quarter of the tuned slip.
    f32 slip;             // offset 0x114
    f32 loadFactor;       // offset 0x118
    // Brake multiplier for each front wheel, initially 0.7. Each rear wheel uses one minus this value.
    f32 front_brake_bias;           // offset 0x11C
    // Each front wheel gets this times front_brake_bias and each rear wheel gets this times (1 - front_brake_bias).
    f32 brake;            // offset 0x120
    f32 speedSteering;    // offset 0x124
    // Steering lock in radians. The mass list uses its sine for the two front steering limits.
    f32 wheelLock;        // offset 0x128
    ValVec3 modelOffset;  // offset 0x12C
};

// Handling multipliers edited by the garage tuning menu.
struct TweakMul {
    f32 mass;     // offset 0x0
    // Scales mx, my and mz. Reset sets 1. The mass_moment slider needs garage result 3, absent from the key map.
    f32 inertia;  // offset 0x4
    // Scales peak power and torque. Reset sets 1. The power slider needs an unmapped garage result of 3.
    f32 engine;   // offset 0x8
    f32 drive;    // offset 0xC
    f32 bump;     // offset 0x10
    f32 rebound;  // offset 0x14
    f32 spring;   // offset 0x18
    f32 grip;     // offset 0x1C
    f32 slip;     // offset 0x20
};

void ClearCarTweaks(void);
void CarSetupEnd(void);
void InitializeVehiclePhysicsParams(CarSetup* s);
void LoadCarChassisParams(CarSetup* s, ValueTable* table);
void LoadCarPhysicsValues(CarSetup* s, const char* name);
TweakMul* FindOrAddTweakMultiplier(const char* name);
void ApplyTweakMultipliers(CarSetup* s, const TweakMul* m);

// masslist.cpp
void InitCarPhysicsParams(CarSetup* out);
void ApplyCarSetupToPhysics(int car, const CarSetup* setup);

#endif
