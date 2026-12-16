#ifndef GAME_COLLSHAPE_H
#define GAME_COLLSHAPE_H

#include "game/common.h"

// The collision shape base class (vtable 0x80333B98, emitted by sphcoll.cpp). Every unit that builds or uses
// shapes includes this one declaration (port ODR work, 2026-11-16).
//
// Why this form (retail evidence):
// - The empty slots (vf0C, vf14, vf28, vf48, vf4C), SetSurface and the dtor are inline: retail's only copies sit
//   in the first linked unit whose vtable needs them (collvol, rigid, carbody, phob, betarace), as weak copies do.
// - vf18 is the first non-inline virtual and sphcoll defines it, so sphcoll emits the vtable, as retail does.

struct RVec3;
struct ValMatrix;  // game/common.h
class CollVolume;
class RigidBody;

// The root of the shapes: only a virtual destructor. Its 0xC table is weak: the linker keeps betarace's, the first; the
// copies in sphcoll, mutphob, obstacles, trackobj, tree and world keep their space as zeros. Class name unproven.
class CollShapeBase {
public:
    virtual ~CollShapeBase(void) {}
};

class CollShape : public CollShapeBase {
public:
    RigidBody* Body(void) { return (RigidBody*)owner; }
    f32 Stiff(void) const { return stiff; }  // Names of the getters unproven
    f32 Skin(void) const { return skin; }
    CollShape(void) {}  // fields set by the builder (betarace's spin box)
    CollShape(u32 data, u32 swap);  // from file data, byte-swapped when `swap`
    // Parameter form, inlined into every builder; store order as mutphob's copy (the only order that keeps
    // SphereGroup and PolyShape identical).
    CollShape(const ValMatrix* frame_, CollVolume* owner_, s32 type_, f32 k, f32 s) {
        frame = (ValMatrix*)frame_;
        owner = owner_;
        data = 0;
        type = type_;
        stiff = k;
        skin = s;
        surface = 100;
        car_friction_flags = 0;
    }
    virtual ~CollShape(void) {}
    virtual void UpdatePosition(void) {}
    virtual void Collide(u8* other) = 0;
    virtual void CollideGround(void) {}
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n);
    virtual void vf1C(const RVec3& force, const RVec3& contact_point, int kind, void* c);
    virtual void Push(void* by, const RVec3& impulse, const RVec3& at, int kind, const RVec3* at2, void* c, f32 weight);
    virtual void OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* c, void* by);  // impulse notice, forwarded to the owner (sphcoll)
    virtual void Reset(void) {}
    virtual void SetData(u8* data);
    virtual u32 GetData(void);
    virtual void SetFrame(ValMatrix* frame);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const = 0;
    virtual f32 Radius(void) = 0;
    virtual void SetSurface(int m) { surface = m; }
    virtual void vf44(u32 v);
    virtual void vf48(void) {}
    virtual void DrawDebug(void) {}
    CollVolume* owner;  // 0x04
    u8* data;           // 0x08
    ValMatrix* frame;        // 0x0C
    f32 stiff;          // 0x10
    f32 skin;           // 0x14
    s32 type;           // 0x18
    u32 car_friction_flags;            // 0x1C
    s32 surface;        // 0x20
};


#endif
