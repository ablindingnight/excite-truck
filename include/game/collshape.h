#ifndef GAME_COLLSHAPE_H
#define GAME_COLLSHAPE_H
// CollShape defines the interface for individual collision shapes.
// Physics uses Collide for contacts and IntersectRay for ray tests.

#include "game/common.h"
#include "game/ptrint.h"

// The collision shape base class. Every unit that builds or uses
// shapes includes this one declaration.
//
// UpdatePosition, CollideGround, Reset and InvalidatePosition are empty inline methods. DrawDebug is in phystask.cpp.
// IntersectRay returns zero by default. OnHit in sphcoll.cpp is the first out-of-line virtual method.

class CollVolume;
class RigidBody;
class StaticCollObject;

// The root of the shapes: only a virtual destructor.
class CollShapeBase {
public:
    // Ends the shape's base lifetime without any cleanup of its own.
    virtual ~CollShapeBase(void) {}
};

// Collision geometry with a frame, surface and owner pointer. CollVolume
// keeps shapes for collision tests and bounds.
class CollShape : public CollShapeBase {
public:
    // Treats the owner as a rigid body without checking its type or supplying a body for an unowned shape.
    RigidBody* Body(void) { return (RigidBody*)owner; }
    f32 Stiff(void) const { return stiff; }
    f32 Skin(void) const { return skin; }
    // Leaves all fields to the derived builder. The three-float BoxShape that uses this path has no game caller.
    CollShape(void) {}  // The three-float BoxShape initializes its own base fields.
    CollShape(StaticCollObject* obj, u32 swap);  // from file data, byte-swapped when `swap`
    // Parameter form, inlined into every builder; store order as mutphob's copy (the only order that keeps
    // SphereGroup and PolyShape identical).
    CollShape(const ValMatrix* frame_, CollVolume* owner_, s32 type_, f32 k, f32 s) {
        frame = frame_;
        owner = owner_;
        data = 0;
        type = type_;
        stiff = k;
        skin = s;
        surface = 100;
        car_friction_flags = 0;
    }
    // Does not delete the owner or frame when a collision volume discards a shape.
    virtual ~CollShape(void) {}
    // Leaves the shape's position alone when the volume updates its transform.
    virtual void UpdatePosition(void) {}
    virtual void Collide(CollShape* other) = 0;
    // Applies no ground response when a rigid body asks this shape to collide with the ground.
    virtual void CollideGround(void) {}
    // Reports a ray miss and leaves the caller's distance and normal untouched.
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n) { return 0; }
    virtual void OnHit(const RVec3& force, const RVec3& contact_point, int kind, void* c);
    virtual void Push(void* by, const RVec3& impulse, const RVec3& at, int kind, const RVec3* at2, void* c, f32 weight);
    virtual void OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* c,
                           void* by);  // impulse notice, forwarded to the owner (sphcoll)
    // Preserves all shape state during the volume's reset pass unless a subclass overrides this hook.
    virtual void Reset(void) {}
    virtual void SetData(u8* q);
    virtual UPtrInt GetData(void);
    virtual void SetFrame(ValMatrix* p_v);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const = 0;
    virtual f32 Radius(void) = 0;
    virtual void SetSurface(int m) { surface = m; }
    virtual void SetCarFrictionFlags(u32 v);
    // Does not invalidate cached positions on car placement. SphereGroup marks its cached frame stale.
    virtual void InvalidatePosition(void) {}
    virtual void DrawDebug(void);
    void CollideSphereWithGround(const RVec3* sphere_center, RVec3* slip, f32 sphere_radius);
    // Body casts this optional volume to RigidBody. File shapes clear owner and store the static object in data.
    CollVolume* owner;  // 0x04
    // Static object; SetData takes its pose for the frame. OnCarHit runs on it from Push (if unowned) and tree felling.
    u8* data;           // 0x08
    // Pose the shape sits in, not owned: its volume's mtx, or a static object's pose (SetFrame).
    const ValMatrix* frame;  // 0x0C
    // Contact stiffness. Shape pairs take the larger value. Ground contact scales penetration by this value.
    f32 stiff;          // 0x10
    // Contact friction coefficient. Shape pairs average the two values. Ground contact uses this one to limit friction.
    f32 skin;           // 0x14
    // Shape tag. Static objects read it before construction to choose which shape to build in place.
    s32 type;           // 0x18
    // Sphere-box friction selection. Both sides test bit 0 and also test bit 1 if their bit 2 values agree.
    u32 car_friction_flags;            // 0x1C
    // Collision sounds pair these IDs. A sphere group passes its surface to its child and member shapes.
    s32 surface;        // 0x20
};

#endif
