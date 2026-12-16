#ifndef GAME_SHAPES_H
#define GAME_SHAPES_H

#include "game/common.h"
#include "game/rvec.h"
#include "game/rmtx.h"
#include "game/body.h"
#include "game/collshape.h"
#include "game/maxf.h"

// The collision shape classes (sphcoll.cpp defines their members and emits their vtables). One declaration for
// every unit that builds or uses them (port ODR work, 2026-11-16). Constructors other units inline are declared
// inline here. Field names unproven unless noted.

class CollVolume;
class PSys;

extern "C" {
void AddCollVolumeOffset(CollVolume* owner, RVec3* position);  // adds the owner's offset (CollVolume 0x30) to a centre (sphcoll)
double sqrt(double x);
}

// The classes below are declared in sphcoll's original order: MWCC emits a unit's vtables in reverse declaration
// order, so this order is what puts sphcoll's tables where retail has them.

// A sphere shape ('SPHR'; vtable __vt__11SphereShape): radius 0x24, local centre 0x28, world centre 0x34.
class SphereShape : public CollShape {
public:
    f32 GetRadius(void) const { return radius; }
    SphereShape(u32 data, u32 swap);  // from file data, byte-swapped when `swap`
    // Parameter form, inlined into every builder (ball, mutphob, obstacles, trackobj, wheel). The owner test reads
    // the member: trackobj passes a null owner and retail still keeps the call.
    SphereShape(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 r, const PlainRVec3& c)
        : CollShape(m, o, 'SPHR', k, s) {
        center = c;
        radius = r;
        world_center.x = 0.0f;
        world_center.y = 0.0f;
        world_center.z = 0.0f;
        ground_slip.x = 0.0f;
        ground_slip.y = 0.0f;
        ground_slip.z = 0.0f;
        in_water = 0;
        water_height = 0.0f;
        center.x = c.x;
        center.y = c.y;
        center.z = c.z;
        if (owner) {
            AddCollVolumeOffset(owner, &center);
        }
    }
    virtual void UpdatePosition(void);
    virtual void Collide(u8* other);
    virtual void CollideGround(void);
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal);
    virtual void Reset(void);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    virtual ~SphereShape(void) {}
    f32 Rad(void) const { return radius; }  // Name of the getter unproven
    f32 radius;    // offset 0x24
    RVec3 center;  // offset 0x28
    RVec3 world_center;     // offset 0x34: world centre
    RVec3 ground_slip;     // offset 0x40
    u8 in_water;        // offset 0x4C
    f32 water_height;       // offset 0x50
};

// A flat sphere ('FLSR', 0x5C bytes; vtable __vt__15FlatSphereShape): radius `across` across its axis, `along`
// along it; bounded by the larger. Built only by obstacles' inlined constructor.
class FlatSphereShape : public SphereShape {
public:
    FlatSphereShape(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 a, f32 b, const PlainRVec3& c)
        : SphereShape(o, m, k, s, MaxF(a, b), c) {
        across = a;
        along = b;
        type = 'FLSR';
    }
    virtual void Collide(u8* other);
    virtual void CollideGround(void);
    virtual ~FlatSphereShape(void);
    f32 across;  // offset 0x54
    f32 along;   // offset 0x58
};

// A sphere re-centred on its attachment (+0x54) each step (vtable 0x80333AA8). Nothing constructs it in retail;
// its vtable is emitted because its members are defined in sphcoll. Class name unproven.
class AttachedSphereShape : public SphereShape {
public:
    AttachedSphereShape(u32 data, u32 swap);
    virtual void UpdatePosition(void);
    virtual void CollideGround(void);
    virtual void OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* ctx, void* by);
    virtual ~AttachedSphereShape(void);
    u8* attach;  // offset 0x54: the attachment
    f32 attachment_offset_x;     // offset 0x58
};

// A sphere bounding a box, with the box half sizes and a 24-float cache (vtable 0x80333A58; constructor at 0x8019F564,
// which mutphob calls). Class name unproven.
class BoxSphereShape : public SphereShape {
public:
    BoxSphereShape(const ValMatrix* m, const RVec3* c, CollVolume* o, f32 k, f32 skin, f32 a, f32 hx, f32 hy, f32 hz);
    virtual void CollideGround(void);
    virtual void Reset(void);
    virtual ~BoxSphereShape(void);
    f32 friction;     // offset 0x54: scales the corner friction limit
    RVec3 half;       // offset 0x58: the box half sizes
    f32 slip[24];     // offset 0x64: the eight corners' slip, x y z each
};

// A sphere whose local centre is reset from +0x54 (vtable 0x80333A08). Nothing constructs it in retail.
// Class name unproven.
class OffsetSphereShape : public SphereShape {
public:
    virtual void vf1C(const RVec3& force, const RVec3& contact_point, int kind, void* c);
    virtual void Reset(void);
    virtual ~OffsetSphereShape(void);
    PlainRVec3 localOffset;  // offset 0x54: the local centre is reset from here
    u8 pad60[0x78 - 0x60];
    u8 b78;                  // offset 0x78
};

// One sphere of a SphereGroup, unscaled. Name unproven.
struct SpherePart {
    f32 x, y, z;  // offset 0x0
    f32 radius;   // offset 0xC
};

// A group of collision volumes ('GRUP', 0x184 bytes; vtable 0x803339B8): parts at 0x178 (count 0x174) and a
// child set at 0x17C. Built by the SphereGroup constructor (retail fn_8019FFD8), which carbody and obstacles call. Class name unproven.
class SphereGroup : public CollShape {
public:
    SphereGroup(const ValMatrix* frame, CollVolume* owner);
    virtual ~SphereGroup(void);
    virtual void UpdatePosition(void);
    virtual void Collide(u8* other);
    virtual void CollideGround(void);
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n);
    virtual void Reset(void);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void SetSurface(int m);
    virtual void vf44(u32 v);
    virtual void vf48(void);
    virtual void DrawDebug(void);
    CollShape* vols[16];  // offset 0x24: the spheres
    SpherePart parts[16];  // offset 0x64: each sphere, unscaled
    f32 box_half_x;   // offset 0x164
    f32 box_half_y;   // offset 0x168
    f32 box_half_z;   // offset 0x16C
    f32 base_radius;   // offset 0x170
    s32 count;  // offset 0x174: parts
    f32 radius;   // offset 0x178
    u8* child;  // offset 0x17C: the child set
    s32 last_update_frame;   // offset 0x180
};

// The capsule base of TubeShape (vtable 0x80333968): radius 0x24, half length 0x28 along the frame's axis.
// Abstract (vf10 and vf38 stay pure). Class name unproven.
class TubeBase : public CollShape {
public:
    TubeBase(u32 data, u32 swap);  // from file data, byte-swapped when `swap`
    TubeBase(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 r, f32 h) : CollShape(m, o, 'TUBE', k, s) {
        rad = r;
        half = h;
    }
    TubeBase(f32 k, f32 s, f32 r, f32 h) : CollShape(0, 0, 'TUBE', k, s) {
        rad = r;
        half = h;
    }
    TubeBase(f32 k, f32 r, f32 h) : CollShape(0, 0, 'TUBE', k, 0.2f) {  // tree's form
        rad = r;
        half = h;
    }
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n);
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    virtual ~TubeBase(void) {}
    f32 Rad(void) const { return rad; }    // Names of the getters unproven
    f32 Half(void) const { return half; }
    f32 rad;   // offset 0x24
    f32 half;  // offset 0x28: half the length between the end spheres
};

// A tube ('TUBE'; vtable __vt__9TubeShape).
class TubeShape : public TubeBase {
public:
    TubeShape(u32 data, u32 swap);  // from file data, byte-swapped when `swap`
    TubeShape(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 r, f32 h) : TubeBase(o, m, k, s, r, h) {}
    TubeShape(f32 k, f32 s, f32 r, f32 h) : TubeBase(k, s, r, h) {}
    TubeShape(f32 k, f32 r, f32 h) : TubeBase(k, r, h) {}
    virtual void Collide(u8* other);
    virtual void CollideGround(void);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual void DrawDebug(void);
    virtual ~TubeShape(void);
};

// A box ('BOX '; vtable __vt__8BoxShape): half sizes 0x24, bounding radius 0x30. Adds slot vf50. Each builder
// inlines its own constructor form (overloads below; their bodies differ in retail, e.g. the radius sum order).
enum BoxWallForm { BOX_WALL };  // selects BoxShape's track wall constructor
class BoxShape : public CollShape {
public:
    BoxShape(u32 data, u32 swap);  // from file data, byte-swapped when `swap`
    // Owner and frame form (obstacles; sphcoll's OrientedBoxShape constructor).
    BoxShape(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 x, f32 y, f32 z) : CollShape(m, o, 'BOX ', k, s) {
        half.x = x;
        half.y = y;
        half.z = z;
        linked_ends = 0;
        radius = 0.2f + (f32)sqrt(z * z + (x * x + y * y));
    }
    // Frame-only form with the default stiffness and skin (collvol's box volume).
    BoxShape(const ValMatrix* m, f32 x, f32 y, f32 z) : CollShape(m, 0, 'BOX ', 50000.0f, 0.2f) {
        half.x = x;
        half.y = y;
        half.z = z;
        linked_ends = 0;
        radius = 0.2f + (f32)sqrt(x * x + y * y + z * z);
    }
    // Half sizes form with every field written here (betarace's spin volume; store order as retail).
    BoxShape(f32 x, f32 y, f32 z) {
        owner = 0;
        data = 0;
        frame = 0;
        stiff = 0.0f;
        skin = 0.0f;
        type = 'BOX ';
        car_friction_flags = 0;
        surface = 100;
        half.x = x;
        half.y = y;
        half.z = z;
        linked_ends = 0;
        radius = 0.2f + (f32)sqrt(x * x + (y * y + z * z));
    }
    // Full sizes form, halved here (trackobj's object volumes).
    BoxShape(f32 k, f32 s, const f32* dims) : CollShape(0, 0, 'BOX ', k, s) {
        f32 h = 0.5f;
        half.Set(dims[0] * h, dims[1] * h, dims[2] * h);
        linked_ends = 0;
        radius = 0.2f + (f32)sqrt(half.x * half.x + half.y * half.y + half.z * half.z);
    }
    // Track wall form (world's "wallvol" boxes): width, height, length; the radius pads by the width.
    BoxShape(BoxWallForm, f32 w, f32 h, f32 l) : CollShape(0, 0, 'BOX ', 0.0f, 0.0f) {
        // PROVISIONAL actual complete half-dimensions installation.
        half.Set(w, h, l);
        linked_ends = 0;
        radius = w + (f32)sqrt(half.x * half.x + half.y * half.y + half.z * half.z);
    }
    virtual void Collide(u8* other);
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    virtual ~BoxShape(void) {}
    virtual ValMatrix* vf50(void) const;  // the frame it collides in
    f32 HalfX(void) const { return half.x; }  // Names of the getters unproven
    f32 HalfY(void) const { return half.y; }
    f32 HalfZ(void) const { return half.z; }
    f32 Rad(void) const { return radius; }
    RVec3 HalfSize(void) const { return RVec3(HalfX(), HalfY(), HalfZ()); }
    RVec3 half;  // offset 0x24
    f32 radius;  // offset 0x30
    s32 linked_ends;     // offset 0x34
};

// A box that keeps its own pose (0x44): a copy of the frame's rotation, and its world centre (0x68) (vtable
// 0x80333868; built by the constructor, retail fn_801A2354). Adds slot vf54 (that pose). Class name unproven.
class OrientedBoxShape : public BoxShape {
public:
    OrientedBoxShape(const ValMatrix* frame, const RVec3& c, CollVolume* owner, f32 k, f32 skin, f32 hx, f32 hy, f32 hz);
    virtual void UpdatePosition(void);
    virtual ValMatrix* vf54(void);
    virtual ~OrientedBoxShape(void);
    RVec3 centre;        // offset 0x38
    ValMatrix pose;           // offset 0x44: its own copy of the frame's rotation, and (0x68) its world centre (vf54)
};

// A ragdoll limb volume ('RAGD'; vtable 0x80333818; built by panelvol's strips). Class name unproven.
class RagdollShape : public CollShape {
public:
    RagdollShape(const ValMatrix* frame, PSys* strip, CollVolume* owner, f32 r);
    virtual void Collide(u8* other);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    virtual ~RagdollShape(void);
    f32 radius;  // offset 0x24
    s32 first_particle;     // offset 0x28
    s32 particle_end;     // offset 0x2C
    PSys* particle_system;     // offset 0x30
};

// A ring ('RING'; vtable __vt__7RingVol): inner radius 0x24, ring width 0x28.
class RingVol : public CollShape {
public:
    RingVol(u32 data, u32 swap);  // from file data, byte-swapped when `swap`
    RingVol(f32 k, f32 s, f32 r, f32 w) : CollShape(0, 0, 'RING', k, s) {  // trackobj's form
        inner = r;
        ring = w;
    }
    virtual void Collide(u8* other);
    virtual void CollideGround(void);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    virtual ~RingVol(void);
    f32 inner;  // offset 0x24
    f32 ring;   // offset 0x28
};

// A bounding plane: unit normal plus distance.
struct PolyPlane {
    ValVec3 n;  // offset 0x0
    f32 d;  // offset 0xC
};

// A rounded edge of a polyhedron volume ("curve": a cylinder around an axis).
struct PolyCurve {
    ValVec3 center;  // offset 0x0
    ValVec3 axis;    // offset 0xC
    f32 radius;    // offset 0x18
};

// A convex polygon volume ('POLY', 0xE0 bytes; vtable 0x80333778; built by the constructor, retail fn_801A3190 / the named-table constructor at 0x801A324C). Class name
// unproven.
class PolyShape : public CollShape {
public:
    PolyShape(const ValMatrix* frame, const PolyPlane* planes, s32 n, const RVec3* lo, const RVec3* hi, f32 k, f32 skin);
    PolyShape(const ValMatrix* frame, const char* name, f32 k, f32 skin);  // from the named .val table (trackobj)
    virtual void Collide(u8* other);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    virtual ~PolyShape(void);
    RVec3 lo;        // offset 0x24: bounds
    RVec3 hi;        // offset 0x30
    PolyPlane planes[8];  // offset 0x3C
    s32 n;           // offset 0xBC: planes
    PolyCurve curves[1];  // offset 0xC0
    s32 num_curves;         // offset 0xDC: curves
};

// The collision mesh used by the track and by mesh shapes (pmesh.cpp).
struct PCell;
struct PTri;
struct PMesh {
    PCell* cells;    // offset 0x0
    s32 numCells;    // offset 0x4
    ValVec3* verts;    // offset 0x8
    s32 numVerts;    // offset 0xC
    PTri* tris;      // offset 0x10
    s32 numTris;     // offset 0x14
};

extern "C" {
void SwapPMesh(PMesh* mesh);
PMesh* LoadPMesh(const char* name);
void ReleasePMesh(PMesh* mesh);
void DrawPMeshWireframe(PMesh* mesh, const ValMatrix* xf);
void FindSphereMeshContacts(PMesh* mesh, const ValVec3* pos, RVec3* out, int* count, const ValMatrix* mesh_frame, f32 radius);
int RaycastPMesh(PMesh* mesh, const ValVec3* org, const ValVec3* dir, f32* t, ValVec3* nrm);
}

// A mesh volume ('PMSH'; vtable 0x80333728; built from a named mesh by obstacles, or from file data); owns its mesh
// at 0x24. Class name unproven.
class MeshShape : public CollShape {
public:
    MeshShape(const ValMatrix* frame, const char* name, CollVolume* owner);  // from the named mesh (0x40 bytes)
    MeshShape(u32 data, u32 inPlace);  // from file data; the mesh is built in place at 0x40 when `inPlace`
    virtual ~MeshShape(void);
    virtual void Collide(u8* other);
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    PMesh* mesh;  // offset 0x24: its mesh (built in place at 0x40 from file data)
    RVec3 min;  // offset 0x28: the mesh's bounds
    RVec3 max;  // offset 0x34
};

// A static world object with a collision volume (vtable 0x803336F8; built by the constructor at 0x801A4A8C, or from file data):
// pose 0x04, its collision shape 0x3C (sol bounds and deletes it through it), the next object 0x44. Not a CollShape.
// Declared last, as in sphcoll. Class name unproven.
class StaticCollObject : public SurfBody {
public:
    StaticCollObject(bool swap, u8* vol);  // from file data; its volume is built in place at vol
    StaticCollObject(u32 a, u32 b, CollShape* s, const ValMatrix* f, ValueNode* c);  // trackobj's solid objects
    virtual ValueNode* Desc(void);
    virtual const char* DynoName(void);
    virtual RVec3* Position(void);
    virtual int IsEnabled(void);
    virtual void SetEnabled(u32 on);
    virtual void SetSurface(int surface);
    virtual s32 GetSurface(void);
    virtual u32 GetEventId(void);
    virtual void SetEventId(u32 id);
    virtual ~StaticCollObject(void);
    ValMatrix pose;     // offset 0x4
    s32 event_id;            // offset 0x34, the scripted event it starts when hit (soevent)
    u32 id;                 // offset 0x38
    CollShape* shape;        // offset 0x3C
    u8 enabled;                  // offset 0x40
    u8 pad41[0x44 - 0x41];
    StaticCollObject* next;  // offset 0x44
    ValueNode* node;         // offset 0x48: its parameters (0: built from file data)
};

extern "C" {
void AddSpherePart(CollShape* grp, const RVec3& center, const RVec3& mat, f32 sphere_radius, f32 stiffness, f32 skin, f32 m, f32 im);  // adds a sphere to a group
void SetSphereGroupBox(CollShape* grp, CollShape* box);  // sets the group's box
}

#endif
