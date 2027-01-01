#ifndef GAME_MASSLIST_H
#define GAME_MASSLIST_H
// Car physics records. GetMassListArrays returns the live arrays and the number of slots in use.
// The solver works on a separate copy for one truck at a time.
#include "game/common.h"
#include "game/mvec4.h"

// A 3-vector in a 4-float slot (w unset). The game has its copy function besides an identical one for MVec4.
struct MassVec : MVec4 {
    // Leaves the physics vector unset on Wii. The PC base constructor clears only the fourth component.
    MassVec(void) {}
    // Sets x, y and z (assigning a ValVec3 uses it too). w is left unset on Wii and zeroed on PC.
    MassVec(f32 x_, f32 y_, f32 z_) {
        x = x_;
        y = y_;
        z = z_;
    }
    // Assigns through a three-float MassVec and returns this vector. The temporary's w is unset on Wii and zero on PC.
    MassVec& operator=(const ValVec3& v) {
        *this = MassVec(v.x, v.y, v.z);
        return *this;
    }
};

// Per-car body state in gMassLists. Holds the pose, velocities, mass and
// inverse mass, plus force and torque accumulators.
struct MassSet {
    MassSet(void);
    // The car's position in the dynamics solver: set from mtx.pos before each step and on reset.
    MassVec pos;    // offset 0x0
    MassVec rot[3]; // offset 0x10 (rows)
    // Both pose setters negate the quaternion vector part and keep w. An invalid position resets it to identity.
    MVec4 quat;     // offset 0x40
    // The car's velocity in the dynamics solver: set from the car's vel before each step and read back after it.
    MassVec vel;    // offset 0x50
    // Angular velocity exchanged with the solver. AddMassListCar seeds Z at 0.0001. An invalid position clears all
    // three axes.
    MassVec angular_velocity;    // offset 0x60
    MVec4 mass;     // offset 0x70 (inertia x, y, z, mass)
    MVec4 invMass;  // offset 0x80 (reciprocals)
    // Force carried into the solver. StepCarBodies adds the flushed force here, with a zero contribution when stuck.
    MassVec force_accumulator;    // offset 0x90
    // Torque passed to and from the solver. A stuck car adds zero from Flush to the torque already here.
    MassVec torque_accumulator;    // offset 0xA0
};

// Per-car wheel and suspension state in gContactSetLists. Stores contact
// forces, normals and reference points alongside the controls.
struct ContactSet {
    ContactSet(void);
    // Travel for all four wheels. The body saves each old value first. The preview adds travel to the wheel height.
    MVec4 suspension_travel;             // offset 0x0
    // Wheel spin angles in radians. Each wheel takes its angle before the remainder modulo two pi is stored back.
    MVec4 wheel_angles;            // offset 0x10
    // Suspension rates feed damping and advance travel each substep. Reset and bad-position recovery clear them.
    MVec4 suspension_velocity;            // offset 0x20
    // Wheel speeds in radians per second. Forward speed divided by each wheel radius gives the starting rates.
    MVec4 wheel_angular_speeds;            // offset 0x30
    MassVec wheel[4];     // offset 0x40, wheel points
    // X is engine angular speed, Y is driven wheel speed and W supplies torque. StepCarBodies floors X at 500 RPM.
    MVec4 engine_state;            // offset 0x80
    // Wheel slip vector with normalized length in W. Above 20000 the step clears slip and halves that wheel's speed.
    MVec4 wheel_slip_state[4];         // offset 0x90
    MassVec wheel_contact_forces[4];       // offset 0xD0, normal plus tyre force (the solver writes it)
    MVec4 nrm[4];         // offset 0x110, per-wheel contact plane normal
    MassVec ref[4];       // offset 0x150, per-wheel contact plane anchor
    // Solver steering, throttle, clutch and gear ratio. The throttle slot gets zero at 9500 RPM or above.
    MVec4 controls;           // offset 0x190
    // Nonnegative brake inputs. The last two wheels take the greater of the brake and eight times the handbrake.
    MVec4 wheel_brake_inputs;           // offset 0x1A0
    u8 pad1B0[0x40];
};

// A car's integrator parameters (IntegrateCarDynamics' rows). Four-wheel lanes are front left, front right, rear left,
// rear right.
struct CrossSet {
    CrossSet(void);
    MVec4 wheel_anchors[4];  // offset 0x0, in body space
    // Each wheel uses a fixed 50 lb mass. Its reciprocal scales suspension force into a velocity change per substep.
    MVec4 inverse_wheel_mass;  // offset 0x40
    // The wheel speed update uses a fixed inertia based on 50 lb and a 2.5 ft radius for every wheel.
    MVec4 inverse_wheel_inertia;  // offset 0x50
    MVec4 drag_and_height;  // offset 0x60: x the drag factor, w the height added where the contact force acts
    // Wheel radii in setup order. Losing a wheel scales its radius by 0.15 until the radii are rebuilt.
    MVec4 wheel_radii;  // offset 0x70
    // Each wheel's contact depth times its stiffness supplies the normal force before damping and limits.
    MVec4 contact_stiffness;  // offset 0x80
    // The solver weights each damping coefficient by contact, then subtracts its product with normal speed.
    MVec4 contact_damping;  // offset 0x90
    // Friction and stiffness fits. The step scales the first pair by grip and the second by slip and airK.
    MVec4 tyre_force_fit;  // offset 0xA0
    MVec4 base_tyre_force_fit;  // offset 0xB0, as set up; StepCarBodies scales the copy above
    // Suspension force starts with each wheel's travel times the negative of its spring rate.
    MVec4 spring_rates;  // offset 0xC0
    // The bump coefficient multiplies only the positive part of the scaled suspension rate for each wheel.
    MVec4 bump_damping;  // offset 0xD0
    // Rebound uses the negative part of the scaled rate. Subtracting that term adds to the damping coefficient.
    MVec4 rebound_damping;  // offset 0xE0
    // Front and rear rates occupy X and Z. Each axle's travel difference gives opposite forces on its two wheels.
    MVec4 sway_rates;  // offset 0xF0
    // Each wheel's bump stop adds force only for travel strictly beyond its own height.
    MVec4 bump_stop_heights;  // offset 0x100
    // Scales excess travel into a force subtracted from that wheel's damped suspension force.
    MVec4 bump_stop_rates;  // offset 0x110
    // Front wheels scale steering by the sine of wheel lock. Rear limits are zero, leaving only toe in the draw angle.
    MVec4 steering_limits;  // offset 0x120
    // Steering offsets added before asin. Setup uses opposite pairs. Shipped events never select a damaged wheel.
    MVec4 toe_offsets;  // offset 0x130
    // Starts at zero for all wheels. Only the unused wheel damage path would vary camber with wheel angle.
    MVec4 camber_angles;  // offset 0x140
    // Each rear wheel gets half the torque balance and each front half the remainder. The solver weights geared speeds.
    MVec4 drive_split;  // offset 0x150
    // Each front wheel gets brake times front bias. Each rear wheel gets brake times the remaining fraction.
    MVec4 brake_torque;  // offset 0x160
    // Only X scales the rear wheel speed difference into equal and opposite torques. The nonzero W goes unused.
    MVec4 rear_coupling;  // offset 0x170
    // Never read or written by name; meaning unknown (MVec4 after rear_coupling, the last of the set).
    MVec4 unk180;  // offset 0x180
};

struct CxEntry {
    s16 hint[2];  // Reset sets hint[0] to -1. Ground queries clear it. StepCarBodies passes it to SetHint.
    s32 surface[4];  // offset 0x4, per wheel
};

void AllocMassLists(int n);
void FreeMassList(void);
void AddMassListCar(void);
void SetMassListMotion(int car, const ValMatrix* mtx, const ValVec3* vel, const ValVec3* avel);
void ResetMassListCar(int car, const ValMatrix* mtx, f32 forward_speed);
void GetCarContactSet(int car, ContactSet** out);
void GetMassListCx(int car, CrossSet** out);
void BlendCarContact(int car, int i, const RVec3* pt, const RVec3* n);
void GetMassListArrays(MassSet** m, ContactSet** cs, CrossSet** cc, CxEntry** cx, s32* n);
void PostUpdateAllCars(void);
void SetMassListFlag(int car, u8 on);
void MassListPostStep(void);
void GetMassListWheelPos(int car, int i, ValVec3* out);

#endif
