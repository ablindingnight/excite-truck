#ifndef GAME_CARSETUP_H
#define GAME_CARSETUP_H
// The truck setup used by the menu model and race physics, plus the race setup's per-vehicle multipliers.
#include "game/common.h"
#include "game/valvec3.h"
#include "game/wheelsetup.h"

// A car's physics setup, read from its physics.val (the car body keeps it twice, setupA and setupB).
struct CarSetup {
    // Mass in kilograms: physics.val "mass" in pounds (3250 lb default), times the tweak and the look's mass factor.
    f32 mass;             // offset 0x0
    // Pitch moment of inertia, kg m^2: physics.val "mx" in lb ft^2 (64000 by default), times the tweak inertia factor.
    f32 mx;               // offset 0x4
    // Yaw moment of inertia, kg m^2: physics.val "my" in lb ft^2 (64000 by default), times the tweak inertia factor.
    f32 my;               // offset 0x8
    // Roll moment of inertia, kg m^2: physics.val "mz" in lb ft^2 (10000 by default), times the tweak inertia factor.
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
    // Collision CG height, m: "collide_cm_height" in inches (30 when missing); the model offset and solver use it.
    f32 collideCmHeight;  // offset 0x20
    // Center of mass height in meters, converted from cm_height in inches. Physics subtracts it from collideCmHeight.
    f32 cmHeight;         // offset 0x24
    // Initial air drag area. StepCarBodies replaces its solver coefficient with a height term.
    f32 airDrag;          // offset 0x28
    // Rear share of drive torque. Each rear wheel gets half this value and each front wheel gets half the remainder.
    f32 torqueBalance;    // offset 0x2C
    // Starts at 4 and takes the drive multiplier. CarGear copies the result from setupA for the final drive.
    f32 finalDrive;       // offset 0x30
    // Forward gears: transmission "num_gears" (5 in 38 of 42 tables, 4 in 3, 6 in 1; 4 before a load); ratios g1-gN.
    s32 numGears;         // offset 0x34
    // Transmission ratios in g1, g2, ... order. The gearbox copies the first numGears from setupA.
    f32 gears[6];         // offset 0x38
    // Peak torque in newton-meters, converted from torque_max in foot-pounds and scaled by the engine multiplier.
    f32 torqueMax;        // offset 0x50
    // Peak power stored in watts from power_max in horsepower. The curve builder scales it and divides by 746.
    f32 powerMax;         // offset 0x54
    // After torque RPM scaling, this is where the two torque curves meet. Equality uses the lower curve.
    f32 torqueRpm;        // offset 0x58
    // Scaled by the power RPM factor to find torque at peak power and where extra falloff starts.
    f32 powerRpm;         // offset 0x5C
    // Engine drag per RPM. The curve builder multiplies it by 1.3515152 before the torque calculation subtracts drag.
    f32 drag;             // offset 0x60
    // Copied into CarElem for the gear shift calculations and the throttle cut above this RPM.
    f32 redline;          // offset 0x64
    // RPM used to fit the lower torque curve at 30 percent of peak torque. Passed without either RPM multiplier.
    f32 idleSpeed;        // offset 0x68
    // Multiplies the heat added during engine boost along with burnRate and boost_heat_factor. Heat is capped at 1.
    f32 ebHeat;           // offset 0x6C
    // Scales the usingBoost force below top speed before the 60 to 140 mph blend from 2.4 to 0.6 times strength.
    f32 ebStrength;       // offset 0x70
    // Duration multiplier for both good landing boosts and drive boosts. The jb_time_factor setting defaults to one.
    f32 jbTime;           // offset 0x74
    // Front sway rate, default 120 lbf per inch. Goes in the first component of sway_rates with zero in the second.
    f32 fsway;            // offset 0x78
    // Rear sway rate, default 60 lbf per inch. Goes in the third component of sway_rates with zero in the fourth.
    f32 rsway;            // offset 0x7C
    // Suspension and tire per wheel, 0 and 1 front, 2 and 3 rear; the chassis' factors scale the defaults.
    WheelSetup wheels[4];  // offset 0x80
    // Tire grip starts at 1.5 times the clamped chassis value on load. The load curve uses 0.9 times grip.
    f32 grip;             // offset 0x110
    // Tire slip starts at twice the chassis value on load. The load curve uses a quarter of the tuned slip.
    f32 slip;             // offset 0x114
    // Scales the 800 and 2000 lbf load points used to fit both grip and slip.
    f32 loadFactor;       // offset 0x118
    // Brake multiplier for each front wheel, initially 0.7. Each rear wheel uses one minus this value.
    f32 front_brake_bias;           // offset 0x11C
    // Each front wheel gets this times front_brake_bias and each rear wheel gets this times (1 - front_brake_bias).
    f32 brake;            // offset 0x120
    // For a PCAR with control flag 0x20, weights the steering reduction from 35 to 100 mph.
    f32 speedSteering;    // offset 0x124
    // Steering lock in radians. The mass list uses its sine for the two front steering limits.
    f32 wheelLock;        // offset 0x128
    // Model offset from the body: (0, -collideCmHeight, -(balance - 0.5) x wheelbase) plus "model_offset" in inches.
    ValVec3 modelOffset;  // offset 0x12C
};

// The unused garage tuning menu would edit these nine multipliers.
struct TweakMul {
    // Multiplies chassis mass before mass_factor. Stays at 1 because the garage never opens the tuning sliders.
    f32 mass;     // offset 0x0
    // Scales mx, my and mz. Reset sets 1. The mass_moment slider needs garage result 3, absent from the key map.
    f32 inertia;  // offset 0x4
    // Scales peak power and torque. Reset sets 1. The power slider needs an unmapped garage result of 3.
    f32 engine;   // offset 0x8
    // Final drive multiplier for the unused gear_ratio slider. It stays at 1 and leaves individual ratios alone.
    f32 drive;    // offset 0xC
    // Bump damping multiplier for all four wheels, fixed at 1 in normal play. Bump stops use separate settings.
    f32 bump;     // offset 0x10
    // Multiplies all four rebound dampers after the axle factors. The unused tuning menu leaves it at 1.
    f32 rebound;  // offset 0x14
    // Four-wheel spring multiplier, fixed at 1 in play. Resting anchors divide wheel load by the resulting rate.
    f32 spring;   // offset 0x18
    // Multiplies grip before the two look factors are averaged into it. The unused grip slider leaves this at 1.
    f32 grip;     // offset 0x1C
    // Slip multiplier before tire_slip_factor, fixed at 1 in play. The second tire fit uses a quarter of final slip.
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
