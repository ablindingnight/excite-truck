#ifndef GAME_CARBODY_H
#define GAME_CARBODY_H
// CarBody ties the wheels and joints of a rigid body to the state it passes to the renderer.
// carbody.cpp runs the car body module. cardmg.cpp defines CarBody::ListDamageParts.

#include "game/common.h"
#include "game/animslot.h"

enum DamageHelperLimits {
    kDamageHelperSlots = 16,
};


// Part damage states; these do not name damage flags.
enum CbJointState {
    kPartIntact = 0,
    kPartStaysAttached = 1,
    kPartHanging = 2,
    kPartGone = 3,
    kPartSwinging = 4,
};

#include "game/psys.h"
#include "game/cardrawwheel.h"
#include "game/playerlook.h"
#include "game/racer.h"
#include "game/carstate.h"
#include "game/carsetup.h"

struct EngineCurve;

// The car body (0x2700 bytes): the rigid body every car, net car and trailer is.
// From 0x1EC onward, an fXXXX field name gives the offset of a field whose purpose is still unknown.

struct DeityBlob;  // deity.h: the car's AI/race controller interface (CarBody::src; DeityCar implements it)
class SphereGroup;
struct CarLayout;
struct CarDesc;
struct CarMesh;  // carmesh.h
class TweakVisitor;
class EngineSound;   // engsnd.h
class TireSound;     // roadsound.h
class CarSoundBase;  // carsound.h

// The contact under a wheel: the force in the car's right and forward directions, and a point on the ground.
struct CbPlane {
    f32 force_right;    // offset 0x0, contact force . body right
    f32 force_forward;  // offset 0x4, contact force . body forward
    ValVec3 ground;     // offset 0x8, contact plane anchor
};

// A wheel's per-step state in the car body (4 of them at 0x23AC).
struct CbWheel {
    // Leaves wheel state untouched. The car body later clears spin, steering, travel and contact for all four wheels.
    CbWheel(void) {}
    // Wheel spin rate for the draw angle correction. FillPacket packs the range [-100, 100] into a byte.
    f32 angularSpeed; // offset 0x0
    // Unread wheel speed in revolutions per minute, converted from angular speed in radians per second after reset.
    f32 rpm;         // offset 0x4
    // Rotation in radians, stored before the solver angle wraps. Drawing adjusts it by angular speed.
    f32 angle;       // offset 0x8
    // Suspension travel from the solver each step, m; the drawn hub y adds it, and front travel scales a rumble.
    f32 suspensionTravel; // offset 0xC
    // Always zero. FillDrawState copies it to the wheel's unread draw field.
    f32 v10;         // offset 0x10
    // Wheel angle in radians. Applying packets steers wheels 0 and 1 together and zeros 2 and 3.
    f32 steer;       // offset 0x14
    // Camber from the wheel's lane of the physics vector. Copied to the draw wheel for rotation about Z.
    f32 camber_angle;         // offset 0x18
    // Previous travel for wheel height interpolation. The unused packet decoder would set both travel samples alike.
    f32 prevSuspensionTravel; // offset 0x1C
    // Live contact uses force.y above 0.01. Playback takes bit 0 of the current wheel flags.
    u8 grounded;     // offset 0x20
    // Wheel position copied from physics. Detachment starts here and adds 0.3 along the car's local y axis.
    ValVec3 contact;   // offset 0x24
    ValVec3 local;     // offset 0x30, body-space mount point
    // Radius subtracted from maximum compression. Gearing blends radii 0 and 3 by torque balance.
    f32 radius;         // offset 0x3C
    // Eight inches minus wheel radius in US setups. The largest excess of interpolated wheel Y can raise the body pose.
    f32 compression_limit_y;         // offset 0x40
    // The wheel's contact plane: ground anchor (PreStep) and contact force along body right and forward (after solve).
    CbPlane plane;   // offset 0x44
    ValVec3 normal;    // offset 0x58, contact plane normal
    s32 groundH;     // offset 0x64, GetGroundSurfaceType's result (an int)
    // Tire slip, not compression: solver slip - 1.4, at least 0 (0 airborne); squeal, steering, rumble, effects use it.
    f32 comp;        // offset 0x68
    // Surface sound code. Only zero with comp above 0.8 adds to player tire squeal. Packet playback is inactive.
    s8 sound;        // offset 0x6C
    // Live stepping keeps mask 0xE. Packing adds ground contact in bit 0 and playback restores the whole byte.
    u32 flags;       // offset 0x70
};

// One body joint / detachable part slot (18 of them at 0x152C, 0x80 bytes; cardmg's damage parts).
struct CbJoint {
    ValMatrix* on;     // offset 0x0, the part's bone frame (0: no such part)
    // Damage point nearest the anchor. Hanging parts bypass the positive index check used for intact parts.
    s32 point;      // offset 0x4
    s32 hub;        // offset 0x8, body point the hinge rides on
    // Hinge angle about the part's axis, radians; UpdateHingedParts moves it by spin within the part's limits.
    f32 angle;      // offset 0xC
    // Hinge angular speed, radians/s: the car's motion drives it; it is damped and held within +-20.
    f32 spin;       // offset 0x10
    // Upper swing bound in radians, pi/2 for matched joints. Swinging joints reflect and reverse spin at either bound.
    f32 limit;      // offset 0x14
    // The part's frame this update: the car's world frame times the hinge pose (UpdateHingedParts); identity on reset.
    ValMatrix cur;       // offset 0x18
    // Previous joint frame for drawing. The first valid update sets it equal to the new frame.
    ValMatrix prev;      // offset 0x48
    // Cleared on reset, damage and restore; the next hinged-part update sets it and copies cur to prev (no stale ease).
    u8 valid;       // offset 0x78
    s32 state;      // offset 0x7C: CbJointState, stored as s32
};

// CarDrawWheel: game/cardrawwheel.h.

// A loose part in the draw state (0x34 bytes): its frame and its bit in the model's part mask.
struct CarDrawPart {
    // Pose for a hanging or swinging part. Sinking moves the position and mirrored drawing flips X on a copy.
    ValMatrix frame;  // offset 0x0
    // Bit for this damage part. Drawing it with its own frame removes that bit from the remaining bone surface mask.
    u32 mask;    // offset 0x30
};

// CarBody::FillDrawState writes this 0xFA8-byte record at buf + draw_state_offset for rendering and damage display.
struct CarDrawState : public AnimSlot {
    // Engine RPM bound to the tachometer. The racing overlay also copies it, but never reads its copy.
    f32 engine_rpm;                  // offset 0x34
    // Cockpit throttle scales bone vector 1, copied to 20. The effects record also gets an unused copy.
    f32 drive_throttle;                  // offset 0x38
    // DrawDriverModel uses this to turn the steering wheel. The dashboard wheel draw needs the unused view mask 8.
    f32 steer_amount;                  // offset 0x3C
    // Brake input copy (FillDrawState); only the never-run cockpit draw reads it.
    f32 brake_input;                  // offset 0x40
    // Unused: the dashboard never draws. It would move the clutch pedal bone by one minus this clutch input.
    f32 drive_clutch;                 // offset 0x44
    // The gear gate reads this as signed. Reverse is -1 and neutral keeps the old X before easing.
    u32 gear;                  // offset 0x48
    // Horizontal speed for the speedometer and slider. The map uses the speed in mph to choose its radius.
    f32 speedXZ;              // offset 0x4C
    // Every car draw snapshot carries 100 here. The renderer ignores it and takes blink visibility separately.
    f32 f50;                  // offset 0x50
    u8 pad54[0x64 - 0x54];
    // Speed copy, m/s (FillDrawState); the effects car data and the view car's surf wave scale (50-150 mph) read it.
    f32 speed;                // offset 0x64
    u8 pad68[0x6E - 0x68];
    // 0x40 skips impaired cars in tags and 0x20 marks damage. Mask 2 stays clear and the dashboard never draws.
    u16 flags;                // offset 0x6E
    // The car's velocity (m/s, world axes), copied by FillDrawState; the effects snapshot takes it.
    ValVec3 vel;              // offset 0x70
    // Per-wheel draw state, written by CarBody::FillDrawState; CarModel::Set poses the wheel models from it.
    CarDrawWheel wheels[4];   // offset 0x7C
    // Fill writes one. The unused blink switch would hide body surfaces when nAdded is zero and frame bit 0x04 is set.
    f32 blink;                // offset 0x22C
    u8 pad230[0x238 - 0x230];
    // Body sway copied into the draw state. The driver uses negative X for roll, Y for lean and Z for pitch.
    ValVec3 sway_angle;               // offset 0x238
    // No named fields: FillDrawState's memset zeroes these bytes with the whole state; nothing else touches them.
    u8 pad244[0x28C - 0x244];
    // damage, display_damage and min_damage (CarBody::FillDrawState); racing.cpp shows them as the dashboard damage bar
    f32 damage[3];            // offset 0x28C
    // Damage state copy (FillDrawState); UpdateEfxCarData hands it to the effects car, which smoke and fire test.
    s32 damage_state;                 // offset 0x298
    u32 model_flags;                 // offset 0x29C (flag bits 0x10000000/0x20000000)
    // FillDrawState leaves the water temperature sample at zero. The gauge clamps it to its key range.
    f32 water_temp;           // offset 0x2A0 (the water gauge reads it)
    u8 pad2A4[0x2A8 - 0x2A4];
    // Engine heat drives the needle. Above 0.66 the pie flashes unless positive overheat holds the alternate arc on.
    f32 heat;                 // offset 0x2A8
    // The oil temperature gauge samples zero here. Its converted key values still set the needle limits.
    f32 oil_temp;             // offset 0x2AC
    // FillDrawState leaves this at zero. The oil pressure gauge reads it only when it has a bone.
    f32 oil_pressure;         // offset 0x2B0
    u8 pad2B4[0x2B8 - 0x2B4];
    // FillDrawState leaves the fuel sample at zero. The fuel gauge reads it only when it has a bone.
    f32 fuel;                 // offset 0x2B8
    u8 pad2BC[0x2C0 - 0x2BC];
    // The controller's Flags() (springcar): 0x20 the player's driver is in control, 0x10 can_progress clear, 0x100
    // gHideHybridRider, 4 no active driver. Bits 0x10/0x20 read by overlay/racing, 0x100 by carmodel.
    u32 raceFlags;            // offset 0x2C0
    // Positive overheat time selects the alternate temperature arc even outside the high-heat blink interval.
    f32 overheat;             // offset 0x2C4
    f32 lapDist;              // offset 0x2C8: distance along this lap
    // Fill copies a scale of 1. ApplyLightScale multiplies it by the saved scale. PostDraw sets it directly.
    f32 light_scale;          // offset 0x2CC
    // Always 1 here. The model copies the frame without scaling its axes and passes the same scale to the wheels.
    f32 scale;                 // offset 0x2D0
    // Turbo time copied for drawing only above FLT_EPSILON, zero otherwise. CarModel::IsBoosting uses that threshold.
    f32 turbo_time_left;                 // offset 0x2D4
    // Placement counter passed to effects so skid strips do not join tire contacts across a car repositioning.
    s32 placement_serial;                 // offset 0x2D8
    u8 pad2DC[0x2E0 - 0x2DC];
    ValVec3 dents[162];       // offset 0x2E0: the body points, eased toward their dented places
    // Count of draw parts appended for hanging or swinging joints. Gone parts clear model bits instead.
    s32 nParts;               // offset 0xA78
    // Frames and masks for hanging or swinging parts. Each matching mask is removed from the remaining body draw.
    CarDrawPart parts[18];    // offset 0xA7C
    RVec3 meshPoints[32];     // offset 0xE24: the flapping parts (CarBody::FillFlappingParts)
    // Set to the mesh point count or zero. Drawing uses the point array and its own bone count instead.
    s32 nMeshPoints;          // offset 0xFA4
};
typedef char CarDrawStateSize[sizeof(CarDrawState) == 0xFA8 ? 1 : -1];

// A race car's rigid body, registered by slot in gRaceCarRecs. Holds its
// wheels, joints, control inputs and damage state.
class CarBody : public RigidBody {
public:
    CarBody(void);
    // The virtual slots (offsets on the right).
    virtual ~CarBody(void);           // 0x0C
    virtual void Init(BodyDesc* d);   // 0x08
    virtual void Reset(void);         // 0x10
    virtual void PostRace(void);          // 0x14
    virtual void Update(void);        // 0x1C (empty)
    virtual void PostUpdate(void);          // 0x20
    virtual void Notify(const RVec3* v, const RVec3* at, int kind, void* c, void* by);  // 0x24
    virtual void FillDrawState(u8* buf);       // 0x28
    virtual s32 GetPacketSize(const RPacket* pk);    // 0x2C: 0x44 bytes
    virtual void ApplyPackets(const RPacket* cur_, const RPacket* prev_, f32 t, s32* cur_size, s32* prev_size);  // 0x30
    virtual s32 FillPacket(RPacket* pk_);    // 0x34
    virtual void OnHit(const RVec3* a, const RVec3* b, int c, void* d);  // 0x48
    virtual void OnImpulse(const RVec3* imp, const RVec3* at, int kind, void* other, void* by);  // 0x4C
    virtual void SetState(const CarPlace* placement);  // 0x54: places the car at a pose
    virtual void Lap(void);           // 0x58: the car completed a lap
    virtual void PostStep(void);          // 0x5C

    // Tests whether boostTime exceeds 0.001, independently of the usingBoost flag.
    bool IsBoosting(void) const { return boostTime > 0.001f; }
    // Treats the gas as on only when throttleInput is strictly above half.
    bool OnGas(void) const { return throttleInput > 0.5f; }
    // Tests remaining turbo time against FLT_EPSILON, so a smaller positive remainder still counts as off.
    bool IsTurboOn(void) const { return turboTimeLeft > FLT_EPSILON; }
    void ListDamageParts(CarDrawState* draw_state);  // cardmg.cpp
    void BuildCollision(CarDesc* desc);
    void OnInit(CarDesc* desc);
    void ResetBody(void);
    void PreStep(void);
    void LoadMesh(const CarDesc* cfg);
    void FreeFlappingParts(void);
    void BuildSpringSystem(void);
    void FillFlappingParts(CarDrawState* draw_state);
    void SetScale(f32 new_scale);
    int CanBeDamaged(void);
    void ClearStuck(void);
    void SetThrottle(f32 throttle);
    void SetBrake(f32 brake);
    f32 GetTreeHitImpulseScale(void);
    void RestoreDamage(void);
    s32 GetGear(void);
    u32 GetGearCount(void);
    void SetLink(u32 v);
    f32 GetBoostStrength(void);
    f32 GetBoostTopSpeed(void);
    int HasReachedJumpAirTime(void);
    void ApplySetup(void);
    void UpdateFlappingParts(void);
    void SetSteering(f32 steer);
    void SetClutchEngagement(f32 engagement);
    void SetHandbrake(f32 handbrake);
    void RequestGear(s32 gear);
    void MarkPlacementTime(void);
    void StartDriveBoost(f32 fraction);
    void StartTurbo(void);
    void StartSpinout(void);
    void AddTuningEntries(TweakVisitor* tune_sink);
    void SetSteerInput(f32 steer);
    void RequestAutoShift(void);
    void RequestAiAutoShift(void);
    void SetRollInput(f32 roll);
    f32 GetBounceX(void);
    f32 GetBounceY(void);
    f32 GetBounceZ(void);
    void SetBoostHeld(int v);
    void SetPitchInput(f32 pitch);

    // Car number (the CarDesc's index); indexes per-car tables such as gCarGears, gHeldEffects and BetaMaster's cars.
    s32 index;                   // offset 0x1EC
    CarDef def;                  // offset 0x1F0: who drives what (copied from the CarDesc)
    // BuildCollision puts the 12 body spheres and their box in this group. ResetBody resets it in place.
    SphereGroup* body_shape;             // offset 0x268
    CarLayout* layout;           // offset 0x26C (carlayout.cpp; cardmg walks its deformable points)
    // This car's entry in the DeityCar array. It supplies race state and the ideal follower to other systems.
    DeityBlob* src;              // offset 0x270
    Respawn block;               // offset 0x274: where the car starts
    PlayerLook look;             // offset 0x2C4: the player's tuning factors (camdefs sets the defaults)
    // Vehicle state pointer. Null on a lookup miss or with rivals off, and rivals are never on, so always null. With
    // one, PostRace would store state and could fade its colors.
    CarStateBlock* state_block;                    // offset 0x328
    CarSetup setupA;             // offset 0x32C, the tuned setup
    // Copy of the tuned setupA, made by Init; SetScale rebuilds setupA from it, but the scale is always 1.
    CarSetup setupB;             // offset 0x464
    // The CarDesc's lodModel (the car model's LOD 1); collision bounds and the wheel and part joints come from it.
    s32 model;                   // offset 0x59C
    // Base vehicle groups for drawing. Zero selects 0x0FF807FF. No event sets type mask 0x400 to add 0x80000000.
    s32 model_flags;                    // offset 0x5A0
    // Body color carried into a shed panel's draw pose. Zero leaves the panel without a color override.
    s32 color;                   // offset 0x5A4
    // Above this speed PCAR slowdown ramps over 5 mph with 3+ wheels grounded, unless boosting on the gas.
    f32 speed_limit;                    // offset 0x5A8
    // Negated susp_y in inches. US data leaves it zero, so the wheel mesh point uses wheel Y plus its physics radius.
    f32 suspension_y_offset;                    // offset 0x5AC
    // Steering scale in radians used for yaw and AI steering. The packet path rebuilding front angles is inactive.
    f32 wheel_lock;                    // offset 0x5B0
    // Base chase distance from the chassis. Camera modes add offsets or scale this value with speed.
    f32 chase_camera_dist;                    // offset 0x5B4
    // Added to the chase target height. The eye height uses twice this lift in kCamDown or when looking back.
    f32 chase_camera_height;                    // offset 0x5B8
    // Front reach along local Z after the model offset. A trailer loses 30 inches unless the race type has bit 0x1000.
    f32 front_extent_z;                    // offset 0x5BC
    // Unused: nothing selects camera mode 0, which would tilt about X by this (0.0174 x chassis head_pitch).
    f32 head_pitch;                    // offset 0x5C0
    // Chassis eye point. Seeds the look-back default in inches. Stored in metres for unused camera mode 0.
    RVec3 head_pos;                    // offset 0x5C4
    // Unused mode 0 look-back eye. All US cars use (0.2 * x, y + 3, z) of head_pos in inches, then scale to metres.
    RVec3 lookback_head_pos;                    // offset 0x5D0
    // Base boost for rising with fewer than three wheels down. Also the default for down_gravity_boost.
    f32 gravity_boost;                    // offset 0x5DC
    // Gravity boost for nonpositive vertical speed with fewer than three wheels down. Defaults to gravity_boost.
    f32 down_gravity_boost;                    // offset 0x5E0
    // Always 1: ResetBody zeroes it and calls SetScale(1), the only call; camera lift and spin torque multiply by it.
    f32 scale;                    // offset 0x5E4
    // Init reads the tree hit class with medium as the default. No game code reads the result.
    s32 treehit_class;                    // offset 0x5E8
    f32 boost;                   // offset 0x5EC: catch-up (deity.cpp), 0..1
    // Blends 1 toward gAirGravityScale at airTime >= 0.3 with fewer than three wheels down and no jump boost.
    f32 air_gravity_blend;                    // offset 0x5F0
    // A damage tweak below -0.0001 replaces the mass ratio with the magnitude of the tweak. Other tweaks scale it.
    f32 damage_factor;                    // offset 0x5F4
    // Layout bone count used to pack and restore one dent offset per bone.
    s32 nPoints;                    // offset 0x5F8
    ValVec3 goal[162];           // offset 0x5FC: spring goals (cardmg)
    ValVec3 ease[162];           // offset 0xD94: eased points
    // Damage parts, 17 of 18 used: InitializeCarDamage fills them; hits, crushes, hinges, wipers, restore, drawing use.
    CbJoint joints[18];          // offset 0x152C
    u8 helper_point[kDamageHelperSlots];  // offset 0x1E2C: each damage helper's nearest damage point (0xFF: none)
    // Bits for damage helpers that already triggered. A set bit prevents another break at that helper point.
    s32 broken_parts;                   // offset 0x1E3C
    // Broken light and window helpers set bits 11 through 18 for drawing. Wheel and hood latch helpers set none here.
    u32 damage_model_flags;                   // offset 0x1E40
    CarState state;              // offset 0x1E44: live damage snapshot
    CarState saved;              // offset 0x20F8: saved copy (cardmg)
    // The four wheels, 0 and 1 front, 2 and 3 rear; Init sizes them from the CarDesc and the chassis' axle nodes.
    CbWheel wheels[4];           // offset 0x23AC
    // Engine sound created for the car. PostUpdate passes the driver's impairment state when the sound exists.
    EngineSound* engineSound;       // offset 0x257C
    TireSound* tireSound;           // offset 0x2580, player cars only
    // Init creates the car's sound object for landing, boost, water, backfire and overheat. The destructor deletes it.
    CarSoundBase* car_sound;        // offset 0x2584
    // Heat sets this countdown from the tuning. Above 0.001 seconds the drive update selects damage state 10.
    f32 overheatTime;                   // offset 0x2588
    // IsBoosting tests for more than 0.001 seconds. Even a negative timer above -2 can affect side force.
    f32 boostTime;                   // offset 0x258C
    // Time left for a push along the ground normal. The bad landing duration stays zero, so the push never runs.
    f32 bad_landing_bounce_time;                   // offset 0x2590
    // Body initialization and reset clear this float. No later calculation reads it.
    f32 f2594;                   // offset 0x2594
    // Time boost has stayed down. A jump boost can become pending only while this is below 0.15 seconds.
    f32 boostHeldTime;                   // offset 0x2598
    // Held boost after timing, heat and damage checks. IsBoostActive accepts this flag or boostTime > 0.001.
    u8 usingBoost;                    // offset 0x259C
    // Selects drive boost strength and top speed. The boost manager also requires IsBoosting before counting it.
    u8 driveBoostActive;              // offset 0x259D
    u8 pad259E[0x25A0 - 0x259E];
    // All four event types use heat mode. Heat > 0.99 with overheatTime < 0.01 resets engineHeat to heatAfterOverheat.
    f32 engineHeat;                   // offset 0x25A0
    // Smoothed unit normal of the wheel-contact plane; PreStep lerps 5% toward the cross product of wheel diagonals and
    // falls back to (0,1,0).
    RVec3 ground_normal;                 // offset 0x25A4
    u8 pad25B0[0x25BC - 0x25B0];
    // Above epsilon this raises boostTime to at least the remaining turbo time before the frame step counts it down.
    f32 turboTimeLeft;                   // offset 0x25BC
    // Vehicle flag 4 refills the turbo timer on every PreStep. Only Mammoth_E sets is_magical_car in dirt.val.
    bool unlimited_turbo;                    // offset 0x25C0
    u8 pad25C1[0x25C4 - 0x25C1];
    // Above 0.01 seconds the water response continues without another grounded wheel, depth or position test passing.
    f32 timeInWater;                   // offset 0x25C4
    // Counts like turbo in the tree hit checks. Player tuning can enable it and a Crush event forces it on.
    u8 destroys_trees;                    // offset 0x25C8
    u8 pad25C9[0x25CC - 0x25C9];
    // StepCarBodies takes engine_state.y. SetState uses forward velocity and packet playback uses speed magnitude.
    f32 driven_wheel_speed;                   // offset 0x25CC
    // Live RPM comes from angular speed. Playback blends samples packed over -2000 to 12000 RPM.
    f32 engineRpm;                   // offset 0x25D0
    // Magnitude of the full velocity, including vertical motion. Compared separately with driven_wheel_speed.
    f32 speed;                   // offset 0x25D4
    // Normally velocity projected onto the car's Z axis. Applying packets sets it to the full speed magnitude.
    f32 forwardSpeed;                   // offset 0x25D8
    // steerAmount moves toward this request at up to 7.5 per second if error times steerAmount is positive, else 15.
    f32 steerInput;                   // offset 0x25DC
    // SetThrottle stores the request. ResetBody and the loading wait clear it. OnGas tests for more than 0.5.
    f32 throttleInput;                   // offset 0x25E0
    // SetBrake stores the input directly. Damage can force full braking and overheating can raise the minimum.
    f32 brake_input;                   // offset 0x25E4
    // Requested clutch engagement. StepCarBodies limits it by engine speed and throttle, then cuts it during a shift.
    f32 clutch_engagement;                   // offset 0x25E8
    // The last two wheel brake inputs take the largest of zero, the regular brake and eight times this value.
    f32 handbrake_input;                   // offset 0x25EC
    // Steering moves at up to 7.5 per second when the delta has the current sign, otherwise 15. Packets interpolate it.
    f32 steerAmount;                   // offset 0x25F0
    // Throttle after the speed limiter (eased over top, off-road or water speed); engine, gears and controls read it.
    f32 drive_throttle;                   // offset 0x25F4
    // Clutch after the drive limits. Copied for drawing and used to scale low-speed steering assist on the ground.
    f32 drive_clutch;                  // offset 0x25F8
    // Throttle for engine sound after the RPM, wheel speed and spinout cuts but before the speed limit adjustment.
    f32 requested_drive_throttle;                   // offset 0x25FC
    // Pitch control. The dive test negates it and the airborne gravity adjustment uses its original sign.
    f32 pitchInput;                   // offset 0x2600
    // Player or AI input for airborne roll. No US chassis sets squishy, so the grounded lateral push is unused.
    f32 rollInput;                   // offset 0x2604
    // Throttle history for backfire. A drop over 0.2 clears it before the random test and the next blend.
    f32 smoothed_throttle;                   // offset 0x2608
    // Rear view for the chase camera, head position and map. ResetBody, player stop and hybrid packet playback clear
    // it.
    u8 look_back;                    // offset 0x260C
    // Boost input used to time a hold. Waiting for loading clears it and packet playback takes it from flag bit 8.
    u8 boostHeld;                    // offset 0x260D
    // A fresh throttle press can add 0.1 to the crash pump inside the single-player timing window.
    u8 throttle_just_pressed;               // offset 0x260E
    u8 pad260F[0x2610 - 0x260F];
    // Zero sets the AI grid target speed to zero before the deity's GetGridTarget. The NetCar blend path is unused.
    s32 link;                    // offset 0x2610
    // Self-righting torque can start at 3 accumulated seconds. Below speed 8 the timer advances at 2.5 times normal.
    f32 self_right_time;                   // offset 0x2614
    // Landing checks still see the previous time aloft before wheel contact resets it to zero.
    f32 airTime;                   // offset 0x2618
    // Speed at takeoff: set each grounded step, held in the air, capped at 0.9 x boost top speed; air lean aims by it.
    f32 air_speed;                   // offset 0x261C
    s32 groundedWheels;              // offset 0x2620: the number of wheels on the ground (0 while the car is in the air)
    // At settle frame 7 with at least 0.3 seconds in air, clear the request before testing lift, heat and damage.
    bool jump_boost_pending;                    // offset 0x2624
    // Skips the air gravity scale during a jump boost. Three or more grounded wheels clear it.
    bool jump_boost_active;                    // offset 0x2625
    u8 pad2626[0x2628 - 0x2626];
    // Steering below -0.75 stamps the left input. An accepted air spin stamps it again for either direction.
    f32 spin_left_input_time;                   // offset 0x2628
    // Steering above 0.75 stamps the right input. A tie selects side 2 and an accepted spin clears this stamp.
    f32 spin_right_input_time;                   // offset 0x262C
    // PreStep records the time while the spin buttons are released. No spin test reads this time.
    f32 spin_buttons_release_time;                   // offset 0x2630
    // Time the spin leaves the backward-facing phase. Pending spins can score after 0.6 s or with airTime below 0.1 s.
    f32 spin_end_time;                   // offset 0x2634
    // Zero means no active air spin. Direction 1 uses the negative sign and flips the spark event. 2 uses positive.
    s32 air_spin_direction;                   // offset 0x2638
    // A trigger locks the side even on a rejected first spin. Air time below 0.5 clears it, allowing either side.
    s32 air_spin_chain_direction;                   // offset 0x263C
    // Records a negative horizontal dot product during a spin. Returning to a nonnegative dot ends the spin.
    bool spin_passed_half_turn;                    // offset 0x2640
    u8 pad2641[0x2644 - 0x2641];
    // Counts spin starts. Below 0.5 seconds aloft, the interrupted-spin award excludes the active spin.
    s32 air_spin_count;                   // offset 0x2644
    // At least three wheels down set 0. Steps 1 to 6 damp spin unless spinning out. No wheels down set 7.
    s32 landing_settle_frame;                   // offset 0x2648
    // On landing frame 7, PCAR dive above 0.9 with stalling enabled builds up to one second and remaps dive at 0.5-1 s.
    f32 stallTime;                   // offset 0x264C
    // StartSpinout sets four seconds. Below 20 mph the remaining time is capped at half a second.
    f32 spinout_time_left;                   // offset 0x2650
    // Rate of the rider sway, radians/s: the spring's velocity (damping 5) that moves sway_angle; ResetBody zeroes it.
    ValVec3 sway_velocity;                   // offset 0x2654
    // Rider sway, radians: a spring (stiffness 100, damping 5) driven by body acceleration; z within -2.5..15 degrees.
    ValVec3 sway_angle;                   // offset 0x2660
    // Sway subtracts 1.5 times the saved vector, then keeps 95% of its X plus 5% of local X and clears Y and Z.
    ValVec3 sway_accel;                   // offset 0x266C
    // Packed position for unused packet playback. The region camera normally gets distance from the ideal follower.
    s32 ilpos;                   // offset 0x2678
    // When set and no player is driving, the solver steers with 4 * steerAmount - 0.6 * yaw rate, clamped to -1..1.
    s32 steerYawDamping;         // offset 0x267C
    // Wii Remote input gives full pitch and roll gains. Other input quarters both and removes pitch lead.
    u8 remote_air_control;       // offset 0x2680
    u8 pad2681[0x2684 - 0x2681];
    // Stores gravity adjusted for lift. The force uses airLift directly and no game code reads this field.
    f32 air_gravity;                   // offset 0x2684
    // A terrain kick awards a launch only when this timer is near zero. A kick sets it to 1.
    f32 terrain_launch_time;                   // offset 0x2688
    // The drive step sets 10 if overheatTime > 0.001. Otherwise it sets 6 if engineHeat > 0.625 and 0 if not.
    s32 damage_state;                   // offset 0x268C
    // All four event types lack 0x4000. Non-negligible damage sets full brake and zero throttle before overheat checks.
    f32 damage;                   // offset 0x2690
    // Shown damage. After the delay it rises by at most half the frame time per update, capped at damage.
    f32 display_damage;                   // offset 0x2694
    // Zero damage floor saved and restored with CarState and copied to damage[2]. Nothing raises it here.
    f32 min_damage;              // offset 0x2698
    // While below half a second this timer advances in place of updating display_damage.
    f32 damage_display_delay;                   // offset 0x269C
    // Starts the 1.5 s crash recovery window. Speed or rotation can extend it to 2.25 s. Only solo presses count.
    f32 crash_time;                   // offset 0x26A0
    // Race place saved on impact (cardmg.cpp); crashmode.cpp passes it to the mode's RespawnCarNearPlace. No effect in
    // any mode: only deity.cpp TeleportCarNearPlace (BetaMaster, the default) uses it, as CanTeleportToPlace's loop
    // bound, and it never reads what that loop writes. Gate, Ring and Crush ignore it.
    s32 crash_place;                   // offset 0x26A4
    // Time with speed below 0.5, drive throttle below 0.1 and brake above 0.9. More than two seconds sets stuck.
    f32 stuckTime;                   // offset 0x26A8
    // Set after more than two seconds with speed below 0.5, drive_throttle below 0.1 and brake_input above 0.9.
    u8 stuck;                    // offset 0x26AC
    u8 pad26AD[0x26B0 - 0x26AD];
    // Wheel whose rotation drives toe and camber offsets. A negative index skips the adjustment.
    s32 damaged_wheel;                   // offset 0x26B0
    // Change in acceleration over the last step (m/s^2); the camera hit shake and the rough-ground rumble scale by it.
    RVec3 push;                  // offset 0x26B4
    // Effects mesh for body particles and aerials. An empty mesh name leaves it null. FreeFlappingParts releases it.
    CarMesh* mesh;               // offset 0x26C0
    // LoadMesh creates this body particle system only for an effects mesh with vertices. FreeFlappingParts leaves the
    // pointer set.
    PSysObj* body_particle_system;                   // offset 0x26C4
    // LoadMesh reserves two vertices, one edge and one pin per aerial. FreeFlappingParts deletes the system without
    // clearing this pointer.
    PSysObj* aerialSys;                   // offset 0x26C8
    // Stays at 1. The terrain helper always returns 1, so the 0.1 blend passes that same value on for drawing.
    f32 light_scale;                   // offset 0x26CC
    // Target of the 0.1 light scale blend. It stays at 1 because GetTerrainCarLightScale ignores the terrain.
    f32 target_light_scale;                   // offset 0x26D0
    // SetState increments this counter. Skid marks use the copy in the effects car to detect a new placement.
    s32 placement_serial;                   // offset 0x26D4
    // Placement time in physics seconds. Impact damage has a 3-second guard and the fallback stuck test waits 5.
    f32 placement_time;                   // offset 0x26D8
    // If hit less than 0.5 s ago and now below 20 mph, skips the force block for three or more grounded wheels.
    f32 last_hit_time;                   // offset 0x26DC
    // Enables squish motion and bone deformation. It also gives the first draw damage value a minimum of 0.01.
    u8 squishy;                    // offset 0x26E0
    u8 pad26E1[0x26E4 - 0x26E1];
    // The squish spring pulls this offset toward zero. Damage uses X for twist, Z for roll and Y for lean.
    RVec3 squish_offset;                 // offset 0x26E4
    // Damage adds an impulse contribution. The squish step damps this velocity before using it to move the offset.
    RVec3 squish_velocity;                 // offset 0x26F0
    // Pitch sampled with a wheel on the ground. Squish motion keeps that input in the air until the next sample.
    f32 squish_pitch_input;                   // offset 0x26FC

    f32 GetSpeed(void) const { return speed; }
    f32 RollInput(void) const { return rollInput; }
    f32 SteerAmount(void) const { return steerAmount; }

    // Accessors used by race modes. The game keeps Mtx in aiobst, Rings in ringchal and Speed and Air in stunts.
    ValMatrix* Mtx(void);           // the car's frame (&mtx)
    f32 Damage(void);          // damage, at 0x2690
    f32 Speed(void) const;     // speed
    s32 Air(void) const;       // groundedWheels: the number of wheels on the ground (0 while in the air)
    s32 Rings(void);           // player index used by ring counters (ringchal)
};

inline f32 CarBody::Damage(void) { return damage; }

// Takes the car's tunables one by one (CarBody::AddTuningEntries; garagetweak's Collector).
class TweakVisitor {
public:
    virtual void Add(const char* name, f32* value, const char* unit, f32 min, f32 max, f32 step) = 0;
};

void BuildTorqueCurveFromConfig(EngineCurve* curve, const CarSetup* cfg, f32 power_scale, f32 torque_rpm_scale,
                                f32 power_rpm_scale);
void InitCarBodyModule(void);
void ShutdownCarBodyModule(void);
void CreateCarManagers(void);
void StepCarBodies(void);
void SetDefaultCarModelMask(u32* flags);
int CarBodyModeKey(int key);
void CarBodyModeDraw(void);
void RegisterRaceCar(CarBody* race_car, int i);
CarBody* GetRaceCarRec(int i);

// Construction order. GetRaceCarRec uses a separate table indexed by car number.
extern CarBody* gCarBodies[kRaceCarSlots];
extern s32 gCarBodyCount;
extern f32 lbl_8055A3A0;  // physics writes it

#endif
