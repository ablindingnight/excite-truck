#ifndef GAME_RIGID_H
#define GAME_RIGID_H
// RigidBody adds mass, inertia and motion to CollVolume. Loose wheels
// inherit the body setup and use the same motion update.

#include "game/common.h"
#include "game/rmtx.h"
#include "game/collvol.h"

// Collision surface kinds (SetSurface / GetSurface). Only this one is named so far; the others stay numbers.
enum SurfaceKind { kSurfaceCar = 109 };  // 0x6D: a car body

// The rigid body: a collision
// volume with mass, inertia, velocities, accumulated forces and the impulses other shapes pushed on it this
// step. The trivial virtuals (vf18, GetPacketSize, IsRigidBody, GetRigidBody, OnImpulse, OnImpulses) are
// inline. NotifyAll is an inline member
// whose body sits in rigid.cpp; other units do not call it.

struct Corner;  // a contact point (corners.cpp)
struct ImpRec;  // one pending impulse (rigid.cpp)

// A rigid body's description: mass and the inertia diagonal after the BodyDesc head (Init passes them to SetMass).
struct RigidDesc : BodyDesc {
    // RigidBody::Init treats this as pounds. The car divides its setup mass by kPound before passing it in.
    f32 mass;  // offset 0x8
    // X moment passed to SetMass. Car setup divides mx by the pound and two foot factors. SetMass applies them again.
    f32 ix;    // offset 0xC
    // Y moment passed to SetMass. Obstacles use my or 10000. SetMass converts with Lb and two applications of Ft.
    f32 iy;    // offset 0x10
    // Z moment passed to SetMass. Cars undo the mass and length conversions first. Obstacles use mz or 10000.
    f32 iz;    // offset 0x14
};

// Collision volume with mass, inertia, linear and angular motion and accumulated forces.
// CarBody uses it as its physics base.
class RigidBody : public CollVolume {
public:
    RigidBody(void);
    virtual void Init(BodyDesc* d);
    virtual void Reset(void);
    // Unused volume hook between PostRace and Update. Makes no change to the rigid body.
    virtual void vf18(void) {}
    virtual void Update(void);
    // Reports 32 bytes without inspecting the packet. No caller uses this size query in the dormant replay path.
    virtual s32 GetPacketSize(const RPacket* p) { return 0x20; }
    virtual void ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* na, s32* nb);
    virtual s32 FillPacket(RPacket* packet);
    // Classifies every rigid body as rigid, even if the separate activity check fails.
    virtual int IsRigidBody(void) { return 1; }
    // Returns this body to the physics loop so it can clear the pending impulse count.
    virtual RigidBody* GetRigidBody(void) { return this; }
    virtual void OnHit(const RVec3* applied_force, const RVec3* at, int kind, void* c);  // 0x48
    // Ignores a single impulse notification, whether it arrives directly or through the body's shape.
    virtual void OnImpulse(const RVec3* v, const RVec3* at, int kind, void* c, void* by) {}  // 0x4C
    // Leaves the accumulated force and torque impulses untouched before the update clears them.
    virtual void OnImpulses(RVec3* f, RVec3* t) {}  // 0x50
    void ResetState(void);
    void SetMass(f32 mass_lb, f32 ix, f32 iy, f32 iz);
    void AddForceAt(const RVec3& f, const RVec3& at);
    void AddTorque(const RVec3& t);
    void AddImpulse(f32 w, const RVec3& v, const RVec3& at);
    void Push(CollShape* obj, void* by, const RVec3* impulse, const RVec3* at, int kind, const RVec3* at2, void* c,
              f32 weight);
    void ClearImpulses(void);
    void NotifyAll(void);  // inline, defined in rigid.cpp
    void VelAt(RVec3* out, const RVec3* point);
    void AccelAt(RVec3* out, const RVec3* point);
    void Flush(RVec3* out_force, RVec3* out_torque);
    void SetState(const ValMatrix* pose, const RVec3& linear_velocity, const RVec3& angular_velocity);
    void UpdateCell(void);
    const RVec3* Vel(void);  // inline, defined in ball.cpp after its first use
    f32 Mass(void) const { return mass; }
    // Head of the contact corner list. AddBodyCorner pushes onto the front and body updates call Hit on each corner.
    Corner* contacts;  // offset 0xD0
    // Mass in kg (SetMass converts from pounds).
    f32 mass;           // offset 0xD4
    // Moments converted from lb ft squared to kg m squared. Air control uses x for pitch torque and z for roll.
    RVec3 inertia;      // offset 0xD8
    // Reciprocal mass in inverse kilograms. Update scales force by this for acceleration and by frame time too for
    // velocity.
    f32 invMass;        // offset 0xE4
    // SetMass copies the inverse inertia diagonal here. Dynamics uses the matrices and never reads this vector.
    RVec3 invInertia;   // offset 0xE8
    // Inverse inertia in body axes (SI): SetMass builds its diagonal; Update and Flush rotate it into worldInvI.
    RMat33 invI;        // offset 0xF4
    // Velocity of the centre of mass in world axes, m/s.
    RVec3 vel;          // offset 0x118
    // Angular velocity in world axes, rad/s.
    RVec3 avel;         // offset 0x124
    // Summed force this step in world axes, N: Update adds gravity; it and Flush add the averaged impulses x 59.94.
    RVec3 force;        // offset 0x130
    // Summed torque this step about the centre of mass, world axes, N m; the impulse torque joins it the same way.
    RVec3 torque;       // offset 0x13C
    // World inverse inertia. Update and Flush rotate invI into this matrix for angular acceleration and contact
    // impulses.
    RMat33 worldInvI;   // offset 0x148
    // Acceleration, world axes, m/s^2: force / mass from Update; for cars, the solver's velocity change x 59.94.
    RVec3 accel;        // offset 0x16C
    // Angular acceleration, rad/s^2, world axes: worldInvI x torque (Update); cars: solver avel change x 59.94.
    RVec3 aaccel;       // offset 0x178
    // The phob grid cell it is listed in (0 for none); UpdateCell moves it between cells and ResetState takes it out.
    struct PhobCell* cell;         // offset 0x184
    // Weighted sum of this step's impulses (AddImpulse); Update or Flush divides by impW, adds it to force, zeroes it.
    RVec3 impF;         // offset 0x188
    // The impulses' weighted torque about mtx.pos, (at - pos) x v; handled like impF.
    RVec3 impT;         // offset 0x194
    // Sum of the queued impulses' weights; Update and Flush divide the summed impulse by it, then zero it.
    f32 impW;           // offset 0x1A0
    // Up to 16 pointers into the shared impulse pool. Combining hits from one body fills the gap with the last entry.
    ImpRec* imps[16];   // offset 0x1A4
    // Push queues up to 16 impulses. Update merges contacts from the same body and clears the queue.
    s32 nImp;           // offset 0x1E4
    // 1 for cars, wheels, balls and debris, an obstacle's corner flag, 0 for panels; the ground checks need it.
    u8 uses_ground_collision;            // offset 0x1E8
    // Both ground checks also require a shape and uses_ground_collision. MutPhob copies groundTest here.
    u8 ground_collision_enabled;            // offset 0x1E9
};

#include "game/corner.h"

Corner* AllocateCornerFromPool(void);
void AllocExternalImpulseTable(int n);
void FreeExternalImpulseTable(void);

extern s32 gExternalImpulseCount;

// Initialise and attach a spring contact for cars and obstacles.
template<class Point>
static inline void AddBodyCorner(RigidBody* body, const Point& pos, f32 spring) {
    Corner* c = AllocateCornerFromPool();
    c->pos = pos;
    c->spring = spring;
    c->friction = 0.5f;
    c->vel.x = 0.0f;
    c->vel.y = 0.0f;
    c->vel.z = 0.0f;
    c->damping = 0.0f;
    c->next = body->contacts;
    body->contacts = c;
}

#endif
