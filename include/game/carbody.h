#ifndef GAME_CARBODY_H
#define GAME_CARBODY_H

#include "game/common.h"
#include "game/psys.h"
#include "game/cardrawwheel.h"
#include "game/respawn.h"
#include "game/rigid.h"
#include "game/carstate.h"
#include "game/wheelsetup.h"

// The car body (0x2700 bytes; vtable emitted by carbody.cpp): the rigid body every car, net car and trailer is.
// One declaration for carbody, netcar, springcar and trailer (port ODR work, 2026-11-16). carbody.cpp reaches
// the body through these fields (a few raw offsets remain); the fields from 0x1EC are the census of carbody's own accesses
// (fXXXX = offset, typed by the accessor; 2026-11-16 offset census) plus the names the other units use. Names unproven.

struct DeityBlob;  // deity.h: the car's AI/race controller interface (CarBody::src; DeityCar implements it)
struct CarStateBlock;  // carstate.cpp: saved per-vehicle damage state
struct CarLayout;
struct CarMesh;  // carmesh.h

// The contact plane under a wheel.
struct CbPlane {
    f32 nRight;     // offset 0x0, ground normal . body right
    f32 nFwd;       // offset 0x4, ground normal . body forward
    f32 ground[3];  // offset 0x8, contact plane anchor
};

// A wheel's per-step state in the car body (4 of them at 0x23AC).
struct CbWheel {
    CbWheel(void) {}
    f32 load;        // offset 0x0
    f32 loadN;       // offset 0x4
    f32 spin;        // offset 0x8
    f32 slip;        // offset 0xC
    f32 v10;         // offset 0x10
    f32 steer;       // offset 0x14
    f32 camber_angle;         // offset 0x18
    f32 prevSlip;    // offset 0x1C
    u8 grounded;     // offset 0x20
    f32 contact[3];  // offset 0x24
    f32 local[3];    // offset 0x30, body-space mount point
    f32 radius;         // offset 0x3C
    f32 compression_limit_y;         // offset 0x40
    CbPlane plane;   // offset 0x44
    f32 normal[3];   // offset 0x58, contact plane normal
    s32 groundH;     // offset 0x64, GetGroundSurfaceType's result (an int)
    f32 comp;        // offset 0x68
    s8 sound;        // offset 0x6C
    u32 flags;       // offset 0x70
};

// A plain 3-vector (carbody's physics tables).
// Plain 3-vector without constructors: copies move words.
typedef ValVec3 HVec;

// Tuned car setup (0x138 bytes): read from the car's physics tables, kept twice in the body (0x32C, 0x464).
struct CbSetup {
    f32 mass;                                                           // 0x00
    f32 mx, my, mz, ftrack, rtrack, wheelbase, balance, collideCmHeight, cmHeight, airDrag, torqueBalance, finalDrive;    // 0x04
    s32 numGears;                                                            // 0x34
    f32 gear_ratios[6];                                                         // 0x38
    f32 torqueMax, powerMax, torqueRpm, powerRpm, drag, redline, idleSpeed, ebHeat, ebStrength, jbTime, fsway, rsway;    // 0x50
    WheelSetup wheels[4];                                             // 0x80
    f32 grip, slip, loadFactor, front_brake_bias, brake, speedSteering, wheelLock;                       // 0x110
    HVec modelOffset;                                                   // 0x12C
};

// A body point (the spring goals and their eased copies; cardmg).
struct DentVec : ValVec3 {
    void AddScaled(const DentVec& v, f32 s) {
        x += v.x * s;
        y += v.y * s;
        z += v.z * s;
    }
};

typedef Vec EVec;

// One body joint / detachable part slot (18 of them at 0x152C, 0x80 bytes; cardmg's damage parts). carbody resets
// the two frames as six identity rows.
struct CbJoint {
    ValMatrix* on;     // offset 0x0, the part's bone frame (0: no such part)
    s32 point;      // offset 0x4
    s32 hub;        // offset 0x8, body point the hinge rides on
    f32 angle;      // offset 0xC
    f32 spin;       // offset 0x10
    f32 limit;      // offset 0x14
    ValMatrix cur;       // offset 0x18
    ValMatrix prev;      // offset 0x48
    u8 valid;       // offset 0x78
    s32 state;      // offset 0x7C: 0 attached, 1 hanging, 2/4 flying, 3 gone
};

// CarDrawWheel: game/cardrawwheel.h.

// A loose part in the draw state (0x34 bytes): its frame and its bit in the model's part mask.
struct CarDrawPart {
    ValMatrix frame;  // offset 0x0
    u32 mask;    // offset 0x30
};

// The car's draw state: what CarBody::FillDrawState writes into the frame buffer at its a8 offset (0xFA8 bytes) for the
// renderer and damage code. Field names unproven.
struct CarDrawState {
    ValMatrix pose;                // offset 0x0
    s16 hint;                 // offset 0x30
    u8 pad32[0x34 - 0x32];
    f32 engine_rpm;                  // offset 0x34
    f32 drive_throttle;                  // offset 0x38
    f32 steer_amount;                  // offset 0x3C
    f32 brake_input;                  // offset 0x40
    f32 drive_brake;                  // offset 0x44
    u32 gear;                  // offset 0x48
    f32 speedXZ;              // offset 0x4C
    f32 f50;                  // offset 0x50
    u8 pad54[0x64 - 0x54];
    f32 speed;                // offset 0x64
    u8 pad68[0x6E - 0x68];
    u16 flags;                // offset 0x6E
    ValVec3 vel;              // offset 0x70
    CarDrawWheel wheels[4];   // offset 0x7C
    f32 blink;                // offset 0x22C
    u8 pad230[0x238 - 0x230];
    f32 sway_angle_x;                 // offset 0x238
    f32 sway_angle_y;                 // offset 0x23C
    f32 sway_angle_z;                 // offset 0x240
    u8 pad244[0x28C - 0x244];
    f32 damage[3];            // offset 0x28C (racing: the dashboard damage colours)
    s32 damage_state;                 // offset 0x298
    u32 model_flags;                 // offset 0x29C (flag bits 0x10000000/0x20000000)
    f32 water_temp;           // offset 0x2A0 (the water gauge reads it)
    u8 pad2A4[0x2A8 - 0x2A4];
    f32 heat;                 // offset 0x2A8
    f32 oil_temp;             // offset 0x2AC
    f32 oil_pressure;         // offset 0x2B0
    u8 pad2B4[0x2B8 - 0x2B4];
    f32 fuel;                 // offset 0x2B8
    u8 pad2BC[0x2C0 - 0x2BC];
    u32 raceFlags;            // offset 0x2C0: bits 0x10/0x20 read by overlay/racing /* Helper name unproven */
    f32 overheat;             // offset 0x2C4
    f32 lapDist;              // offset 0x2C8: distance along this lap
    f32 alpha;                // offset 0x2CC
    f32 scale;                 // offset 0x2D0
    f32 turbo_time_left;                 // offset 0x2D4
    s32 placement_serial;                 // offset 0x2D8
    u8 pad2DC[0x2E0 - 0x2DC];
    DentVec dents[162];       // offset 0x2E0: the body points, eased toward their dented places
    s32 nParts;               // offset 0xA78
    CarDrawPart parts[18];    // offset 0xA7C
    RVec3 meshPoints[32];     // offset 0xE24: the flapping parts (carbody FillCarFlappingParts)
    s32 nMeshPoints;          // offset 0xFA4
};
typedef char CarDrawStateSize[sizeof(CarDrawState) == 0xFA8 ? 1 : -1];

// The car's identity (name, model, vehicle): copied from its description (0x6C) into the body (0x1F4).
struct CbIdent {
    char name[0x40];   // 0x00
    char model[0x20];  // 0x40 (0x234 in the body)
    s32 w60;           // 0x60
    s32 w64;           // 0x64
    s32 vehicle;       // 0x68 (0x25C)
    u8 player_slot_flags;            // 0x6C
    s32 model_flags;           // 0x70
};

// A car's description (the BodyDesc CarBody::Init gets): the rigid-body mass and inertia, then the car's blocks.
// Names unproven.
struct CarDesc : RigidDesc {
    Respawn block;      // offset 0x18 (copied to the body's 0x274)
    s32 car_type;            // offset 0x68
    CbIdent ident;      // offset 0x6C (copied to the body's 0x1F4)
    s32 index;          // offset 0xE0
    s32 model;          // offset 0xE4
    s32 fE8;            // offset 0xE8
    char part[0x20];    // offset 0xEC: the damage-part set name (empty: none)
    f32 wheel[4];       // offset 0x10C
};

class CarBody : public RigidBody {
public:
    CarBody(void);
    // The destructor is declared first: MWCC emits the vtable where the first-declared non-inline virtual is
    // defined, and Init's body is an extern "C" aid in carbody.cpp. (Overrides keep their base slots in any order.)
    virtual ~CarBody(void);           // 0x0C
    virtual void Init(BodyDesc* d);   // 0x08
    virtual void Reset(void);         // 0x10
    virtual void PostRace(void);          // 0x14
    virtual void Update(void);        // 0x1C (empty)
    virtual void PostUpdate(void);          // 0x20
    virtual void Notify(const RVec3* v, const RVec3* at, int kind, void* c, void* by);  // 0x24
    virtual void FillDrawState(u8* buf);       // 0x28
    virtual s32 GetPacketSize(const RPacket* pk);    // 0x2C: 0x44 bytes
    virtual void ApplyPackets(f32 t, const RPacket* a, const RPacket* b, s32* na, s32* nb);  // 0x30
    virtual s32 FillPacket(RPacket* pk);    // 0x34
    virtual void OnHit(const RVec3* a, const RVec3* b, int c, void* d);  // 0x48
    virtual void OnImpulse(const RVec3* v, const RVec3* at, int kind, void* c, void* by);  // 0x4C
    virtual void SetState(const CarPlace* s);  // 0x54: places the car at a pose
    virtual void vf58(void);          // 0x58
    virtual void PostStep(void);          // 0x5C

    bool IsBoosting(void) const { return boostTime > 0.001f; }  // Name unproven
    bool OnGas(void) const { return throttleInput > 0.5f; }  // Name unproven
    bool IsTurboOn(void) const { return turboTimeLeft > __float_epsilon[0]; }  // Name unproven

    s32 index;                   // offset 0x1EC
    s32 car_type;                    // offset 0x1F0
    CbIdent ident;               // offset 0x1F4
    CollShape* body_shape;             // offset 0x268
    CarLayout* layout;           // offset 0x26C (carlayout.cpp; cardmg walks its deformable points)
    DeityBlob* src;              // offset 0x270
    Respawn block;               // offset 0x274: where the car starts
    u8 pad2C4[0x2C8 - 0x2C4];
    f32 speed_limiter_offset;                    // offset 0x2C8
    f32 boost_duration_factor;                    // offset 0x2CC
    f32 boost_top_speed;                    // offset 0x2D0
    f32 boost_heat_factor;                    // offset 0x2D4
    f32 boost_strength_factor;                    // offset 0x2D8
    f32 engine_power_factor;                    // offset 0x2DC
    u8 pad2E0[0x2E4 - 0x2E0];
    f32 torque_rpm_factor;                    // offset 0x2E4
    f32 power_rpm_factor;                    // offset 0x2E8
    f32 mass_factor;                    // offset 0x2EC
    u8 pad2F0[0x2F4 - 0x2F0];
    f32 f2F4;                    // offset 0x2F4
    f32 f2F8;                    // offset 0x2F8
    f32 tire_slip_factor;                    // offset 0x2FC
    u8 pad300[0x314 - 0x300];
    f32 damage_tweak;                    // offset 0x314
    f32 environment_damage_factor;                    // offset 0x318
    u8 pad31C[0x328 - 0x31C];
    CarStateBlock* state_block;                    // offset 0x328
    CbSetup setupA;              // offset 0x32C
    CbSetup setupB;              // offset 0x464
    s32 model;                   // offset 0x59C
    s32 model_flags;                    // offset 0x5A0
    s32 f5A4;                    // offset 0x5A4
    f32 speed_limit;                    // offset 0x5A8
    f32 suspension_y_offset;                    // offset 0x5AC
    f32 wheel_lock;                    // offset 0x5B0
    f32 chase_camera_dist;                    // offset 0x5B4
    f32 chase_camera_height;                    // offset 0x5B8
    f32 front_extent_z;                    // offset 0x5BC
    f32 head_pitch;                    // offset 0x5C0
    f32 head_pos_x;                    // offset 0x5C4
    f32 head_pos_y;                    // offset 0x5C8
    f32 head_pos_z;                    // offset 0x5CC
    f32 lookback_head_pos_x;                    // offset 0x5D0
    f32 lookback_head_pos_y;                    // offset 0x5D4
    f32 lookback_head_pos_z;                    // offset 0x5D8
    f32 gravity_boost;                    // offset 0x5DC
    f32 down_gravity_boost;                    // offset 0x5E0
    f32 scale;                    // offset 0x5E4
    s32 treehit_class;                    // offset 0x5E8
    f32 f5EC;                    // offset 0x5EC
    f32 air_gravity_blend;                    // offset 0x5F0
    f32 damage_factor;                    // offset 0x5F4
    s32 nPoints;                    // offset 0x5F8
    DentVec goal[162];           // offset 0x5FC: spring goals (cardmg)
    DentVec ease[162];           // offset 0xD94: eased points (names unproven)
    CbJoint joints[18];          // offset 0x152C
    u8 pad1E2C[0x1E3C - 0x1E2C];
    s32 broken_parts;                   // offset 0x1E3C
    u32 damage_model_flags;                   // offset 0x1E40
    CarState state;              // offset 0x1E44: live damage snapshot
    CarState saved;              // offset 0x20F8: saved copy (cardmg)
    CbWheel wheels[4];           // offset 0x23AC
    u8* engineSound;                   // offset 0x257C
    u8* tireSound;                   // offset 0x2580
    u8* car_sound;                   // offset 0x2584
    f32 overheatTime;                   // offset 0x2588
    f32 boostTime;                   // offset 0x258C
    f32 bad_landing_bounce_time;                   // offset 0x2590
    f32 f2594;                   // offset 0x2594
    f32 boostHeldTime;                   // offset 0x2598
    u8 usingBoost;                    // offset 0x259C
    u8 driveBoostActive;              // offset 0x259D
    u8 pad259E[0x25A0 - 0x259E];
    f32 engineHeat;                   // offset 0x25A0
    RVec3 ground_normal;                 // offset 0x25A4
    u8 pad25B0[0x25BC - 0x25B0];
    f32 turboTimeLeft;                   // offset 0x25BC
    bool unlimited_turbo;                    // offset 0x25C0
    u8 pad25C1[0x25C4 - 0x25C1];
    f32 timeInWater;                   // offset 0x25C4
    u8 destroys_trees;                    // offset 0x25C8
    u8 pad25C9[0x25CC - 0x25C9];
    f32 driven_wheel_speed;                   // offset 0x25CC
    f32 engineRpm;                   // offset 0x25D0
    f32 speed;                   // offset 0x25D4
    f32 forwardSpeed;                   // offset 0x25D8
    f32 steerInput;                   // offset 0x25DC
    f32 throttleInput;                   // offset 0x25E0
    f32 brake_input;                   // offset 0x25E4
    f32 clutch_engagement;                   // offset 0x25E8
    f32 handbrake_input;                   // offset 0x25EC
    f32 steerAmount;                   // offset 0x25F0
    f32 drive_throttle;                   // offset 0x25F4
    f32 drive_brake;                   // offset 0x25F8
    f32 requested_drive_throttle;                   // offset 0x25FC
    f32 pitchInput;                   // offset 0x2600
    f32 rollInput;                   // offset 0x2604
    f32 smoothed_throttle;                   // offset 0x2608
    u8 look_back;                    // offset 0x260C
    u8 boostHeld;                    // offset 0x260D
    u8 throttle_pressed;                    // offset 0x260E
    u8 pad260F[0x2610 - 0x260F];
    s32 link;                    // offset 0x2610
    f32 self_right_time;                   // offset 0x2614
    f32 airTime;                   // offset 0x2618
    f32 air_speed;                   // offset 0x261C
    s32 airborne;                // offset 0x2620
    bool jump_boost_pending;                    // offset 0x2624
    bool jump_boost_active;                    // offset 0x2625
    u8 pad2626[0x2628 - 0x2626];
    f32 spin_left_input_time;                   // offset 0x2628
    f32 spin_right_input_time;                   // offset 0x262C
    f32 spin_buttons_release_time;                   // offset 0x2630
    f32 spin_end_time;                   // offset 0x2634
    s32 air_spin_direction;                   // offset 0x2638
    s32 air_spin_chain_direction;                   // offset 0x263C
    bool spin_passed_half_turn;                    // offset 0x2640
    u8 pad2641[0x2644 - 0x2641];
    s32 air_spin_count;                   // offset 0x2644
    s32 landing_settle_frame;                   // offset 0x2648
    f32 stallTime;                   // offset 0x264C
    f32 spinout_time_left;                   // offset 0x2650
    f32 sway_velocity_x;                   // offset 0x2654
    f32 sway_velocity_y;                   // offset 0x2658
    f32 sway_velocity_z;                   // offset 0x265C
    f32 sway_angle_x;                   // offset 0x2660
    f32 sway_angle_y;                   // offset 0x2664
    f32 sway_angle_z;                   // offset 0x2668
    f32 sway_accel_x;                   // offset 0x266C
    f32 sway_accel_y;                   // offset 0x2670
    f32 sway_accel_z;                   // offset 0x2674
    s32 ilpos;                   // offset 0x2678
    s32 steerYawDamping;         // offset 0x267C
    u8 f2680;                    // offset 0x2680
    u8 pad2681[0x2684 - 0x2681];
    f32 air_gravity;                   // offset 0x2684
    f32 terrain_launch_time;                   // offset 0x2688
    s32 damage_state;                   // offset 0x268C
    f32 damage;                   // offset 0x2690
    f32 display_damage;                   // offset 0x2694
    f32 f2698;                   // offset 0x2698
    f32 damage_display_delay;                   // offset 0x269C
    f32 crash_time;                   // offset 0x26A0
    s32 crash_place;                   // offset 0x26A4
    f32 stuckTime;                   // offset 0x26A8
    u8 stuck;                    // offset 0x26AC
    u8 pad26AD[0x26B0 - 0x26AD];
    s32 damaged_wheel;                   // offset 0x26B0
    RVec3 push;                  // offset 0x26B4
    CarMesh* mesh;               // offset 0x26C0
    PSysObj* body_particle_system;                   // offset 0x26C4
    PSysObj* aerialSys;                   // offset 0x26C8
    f32 light_scale;                   // offset 0x26CC
    f32 target_light_scale;                   // offset 0x26D0
    s32 placement_serial;                   // offset 0x26D4
    f32 placement_time;                   // offset 0x26D8
    f32 last_hit_time;                   // offset 0x26DC
    u8 squishy;                    // offset 0x26E0
    u8 pad26E1[0x26E4 - 0x26E1];
    RVec3 squish_offset;                 // offset 0x26E4
    RVec3 squish_velocity;                 // offset 0x26F0
    f32 squish_pitch_input;                   // offset 0x26FC

    f32 GetSpeed(void) const { return speed; }  // Names of the getters unproven
    f32 RollInput(void) const { return rollInput; }
    f32 SteerAmount(void) const { return steerAmount; }
};

// The car body as the race sees it (GetRaceCarRec(id) returns it): the same object, with the accessors other units
// call on it. A shared view so every unit uses one declaration; the mangled names keep RaceCarRec (no symbol churn).
// The accessors are inline, defined in the unit retail keeps their weak copy in (Mtx: aiobst, F2690: betarace,
// Rings: ringchal; Speed/Air: stunts). Names unproven.
struct RaceCarRec : CarBody {
    ValMatrix* Mtx(void);           // the car's frame (&mtx)
    f32 F2690(void);           // damage, at 0x2690 (non-const in retail)
    f32 Speed(void) const;     // speed
    s32 Air(void) const;       // airborne (0 while airborne)
    s32 Rings(void);           // player index used by ring counters (ringchal)
};

extern "C" {
RaceCarRec* GetRaceCarRec(int i);

void SetCarSteerInput(CarBody* car, f32 steer);
void SetCarHandbrake(CarBody* car, f32 handbrake);
void SetCarClutchEngagement(CarBody* car, f32 engagement);
void SetCarPitchInput(CarBody* car, f32 pitch);
void SetCarRollInput(CarBody* car, f32 roll);
void SetCarBoostHeld(CarBody* car, int v);

s32 GetCarGear(CarBody* body);
void RequestCarGear(CarBody* car, s32 gear);
void RequestCarAutoShift(CarBody* car);
void RequestAiCarAutoShift(CarBody* car);

void ApplyCarSetup(CarBody* car);
void ClearCarStuck(CarBody* car);
void StartCarSpinout(CarBody* car);
void RestoreCarDamage(CarBody* car);
void MarkCarPlacementTime(CarBody* car);

f32 GetCarBounceX(CarBody*);
f32 GetCarBounceY(CarBody*);
f32 GetCarBounceZ(CarBody*);
}

extern s32 gCarBodyCount;

#endif
