#ifndef GAME_SHAPES_H
#define GAME_SHAPES_H
// Concrete collision shapes share the CollShape interface.
// Loose wheels use spheres. Course obstacles can use boxes or tubes.

#include "game/common.h"
#include "game/rvec.h"
#include "game/rmtx.h"
#include "game/body.h"
#include "game/collshape.h"
#include "game/sphcoll.h"
#include "game/maxf.h"

// Collision shape hierarchy (defined in sphcoll.cpp; used by carbody, wheel, obstacles,
// trackobj, pmesh and world).

class PSys;

void AddCollVolumeOffset(CollVolume* owner,
                         RVec3* position);  // adds the owner's offset (CollVolume 0x30) to a centre (sphcoll)
extern "C" {
double sqrt(double x);
}

// The classes below are declared in sphcoll's original order: it decides the order of sphcoll's vtables.

// A sphere shape ('SPHR'; vtable __vt__11SphereShape): radius 0x24, local centre 0x28, world centre 0x34.
class SphereShape : public CollShape {
public:
    f32 GetRadius(void) const { return radius; }
    SphereShape(StaticCollObject* obj, u32 swap);  // from file data, byte-swapped when `swap`
    // Parameter form, inlined into every builder (ball, mutphob, obstacles, trackobj, wheel). The owner test reads
    // the member: the call stays even though trackobj passes a null owner.
    SphereShape(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 r, const ValVec3& c)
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
        center.Set(c);
        if (owner) {
            AddCollVolumeOffset(owner, &center);
        }
    }
    virtual void UpdatePosition(void);
    virtual void Collide(CollShape* other);
    virtual void CollideGround(void);
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal);
    virtual void Reset(void);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void) { return radius; }
    virtual void DrawDebug(void);
    // Leaves the sphere's owner and frame alone when the sphere or a derived shape is destroyed.
    virtual ~SphereShape(void) {}
    f32 Rad(void) const { return radius; }
    // Radius; a track.sol sphere of surface 0x3EB gets 3.35 added when its data is first swapped.
    f32 radius;    // offset 0x24
    // Centre in the shape's frame, plus the owner's offset; UpdatePosition turns it into world_center.
    RVec3 center;  // offset 0x28
    RVec3 world_center;     // offset 0x34: world centre
    // Tangential displacement used for ground friction. Its length is capped at 0.02 and a missed projection clears it.
    RVec3 ground_slip;     // offset 0x40
    // Surface 7 sets the water flag. It gates buoyancy and prevents repeated entry sounds while set.
    u8 in_water;        // offset 0x4C
    // No US object uses the cube shape. It would save surface 7's height to measure water depth above its bottom.
    f32 water_height;       // offset 0x50
};

// A flat sphere ('FLSR', 0x5C bytes; vtable __vt__15FlatSphereShape): radius `across` across its axis, `along`
// along it; bounded by the larger. Built only by obstacles' inlined constructor.
class FlatSphereShape : public SphereShape {
public:
    // Uses the larger radius for the bounding sphere and keeps the separate across and along radii.
    FlatSphereShape(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 a, f32 b, const ValVec3& c)
        : SphereShape(o, m, k, s, MaxF(a, b), c) {
        across = a;
        along = b;
        type = 'FLSR';
    }
    virtual void Collide(CollShape* other);
    virtual void CollideGround(void);
    // Radius perpendicular to local Y. Near coincident centers use the larger of the two radii.
    f32 across;  // offset 0x54
    // Fiji boulders use y_rad along local Y. The center direction weights it. The polygon test is unused.
    f32 along;   // offset 0x58
};

// A sphere re-centred on its attachment (+0x54) each step. The game never constructs it;
// its members are defined in sphcoll.
class AttachedSphereShape : public SphereShape {
public:
    AttachedSphereShape(StaticCollObject* obj, u32 swap);
    virtual void UpdatePosition(void);
    virtual void CollideGround(void);
    virtual void OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* ctx, void* by);
    u8* attach;  // offset 0x54: the attachment
    // An attached sphere would add this X shift after subtracting its owner's offset. No such shape is built.
    f32 attachment_offset_x;     // offset 0x58
};

// Unused: only mutphob builds one, for a cube chunk, and no chunk is a cube (nor is any chunk placed in the US). A
// sphere bounding a box, with the box half sizes and a 24-float cache.
class BoxSphereShape : public SphereShape {
public:
    BoxSphereShape(const ValMatrix* m, const RVec3* c, CollVolume* o, f32 k, f32 skin, f32 a, f32 hx, f32 hy, f32 hz);
    virtual void CollideGround(void);
    virtual void Reset(void);
    f32 friction;     // offset 0x54: scales the corner friction limit
    RVec3 half;       // offset 0x58: the box half sizes
    RVec3 slip[8];    // offset 0x64: the slip of each corner
};

// A sphere whose local centre is reset from +0x54. The game never constructs it.
class OffsetSphereShape : public SphereShape {
public:
    virtual void OnHit(const RVec3& force, const RVec3& contact_point, int kind, void* c);
    virtual void Reset(void);
    ValVec3 localOffset;     // offset 0x54: the local centre is reset from here
    u8 pad60[0x78 - 0x60];
    // Reset clears this byte after restoring the local offset. No game code reads it.
    u8 b78;                  // offset 0x78
};

// One sphere of a SphereGroup, unscaled.
struct SpherePart {
    // Local sphere center saved before scaling. Reset restores the original offset at unit scale.
    ValVec3 center;  // offset 0x0
    // Original radius of this child sphere. The only car scale request multiplies it by 1 on reset.
    f32 radius;      // offset 0xC
};

class OrientedBoxShape;

// A group of collision volumes ('GRUP', 0x184 bytes): parts at 0x64 (count 0x174), radius
// at 0x178, and a box around them at 0x17C. carbody and obstacles call its SphereGroup constructor.
class SphereGroup : public CollShape {
public:
    SphereGroup(const ValMatrix* a, CollVolume* b);
    virtual ~SphereGroup(void);
    virtual void UpdatePosition(void);
    virtual void Collide(CollShape* other);
    virtual void CollideGround(void);
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* out);
    virtual void Reset(void);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void SetSurface(int v);
    virtual void SetCarFrictionFlags(u32 v);
    // Sets the last update frame to -1 so the next group update refreshes the spheres even within the same frame.
    virtual void InvalidatePosition(void) { last_update_frame = -1; }
    virtual void DrawDebug(void);
    void Update(void);
    void Scale(f32 s);
    CollShape* vols[16];  // offset 0x24: the spheres
    SpherePart parts[16];  // offset 0x64: each sphere, unscaled
    // The child box's unscaled half extents (SetSphereGroupBox); Scale sets the box to them times s.
    ValVec3 box_half;   // offset 0x164
    // Unscaled bound saved when a sphere enlarges the group. Includes 0.5 beyond center distance plus radius.
    f32 base_radius;   // offset 0x170
    s32 count;  // offset 0x174: parts
    // Adding a sphere can grow the bound to its center distance plus its radius plus 0.5. Scale uses base_radius.
    f32 radius;   // offset 0x178
    OrientedBoxShape* child;  // offset 0x17C: the box around them
    // Physics frame of the last child position update. Reset and invalidation set -1 to force another pass.
    s32 last_update_frame;   // offset 0x180
};

// The capsule base of TubeShape: radius 0x24, half length 0x28 along the frame's axis.
// Abstract (vf10 and vf38 stay pure).
class TubeBase : public CollShape {
public:
    TubeBase(StaticCollObject* obj, u32 swap);  // from file data, byte-swapped when `swap`
    // Stores the tube's radius and half length with the supplied owner, frame, stiffness and skin.
    TubeBase(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 r, f32 h) : CollShape(m, o, 'TUBE', k, s) {
        rad = r;
        half = h;
    }
    // Starts an ownerless tube with a null frame and takes the skin and both dimensions from the caller.
    TubeBase(f32 k, f32 s, f32 r, f32 h) : CollShape(0, 0, 'TUBE', k, s) {
        rad = r;
        half = h;
    }
    // Uses a fixed skin of 0.2 for the tree tube. Its frame and owner start null.
    TubeBase(f32 k, f32 r, f32 h) : CollShape(0, 0, 'TUBE', k, 0.2f) {  // tree's form
        rad = r;
        half = h;
    }
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n);
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    // Performs no extra cleanup of the tube's frame or owner when TubeShape is destroyed.
    virtual ~TubeBase(void) {}
    f32 Rad(void) const { return rad; }
    f32 Half(void) const { return half; }
    // Tube radius about its axis; a file tube of surface 0x3EB gets 3.35 more when swapped on load.
    f32 rad;   // offset 0x24
    f32 half;  // offset 0x28: half the length between the end spheres
};

// A tube ('TUBE'; vtable __vt__9TubeShape).
class TubeShape : public TubeBase {
public:
    TubeShape(StaticCollObject* obj, u32 swap);  // from file data, byte-swapped when `swap`
    // Uses h as half length for hinged chunks and box edges. Shipped tables omit tube, do_tube and post.
    TubeShape(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 r, f32 h) : TubeBase(o, m, k, s, r, h) {}
    // Unused so_tube builder. Its caller passes stiffness 50000 and skin 1 for a tube with no owner or frame.
    TubeShape(f32 k, f32 s, f32 r, f32 h) : TubeBase(k, s, r, h) {}
    // Builds a tree tube with stiffness 50000, skin 0.2, scaled radius and half height, and no owner or frame.
    TubeShape(f32 k, f32 r, f32 h) : TubeBase(k, r, h) {}
    virtual void Collide(CollShape* other);
    virtual void CollideGround(void);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual void DrawDebug(void);
};

// A box ('BOX '; vtable __vt__8BoxShape): half sizes 0x24, bounding radius 0x30. Adds slot GetFrame. Each builder
// inlines its own constructor form (overloads below).
enum BoxWallForm { BOX_WALL };  // selects BoxShape's track wall constructor
class BoxShape : public CollShape {
public:
    BoxShape(StaticCollObject* obj, u32 swap);  // from file data, byte-swapped when `swap`
    // Owner and frame form (obstacles; sphcoll's OrientedBoxShape constructor).
    BoxShape(CollVolume* o, const ValMatrix* m, f32 k, f32 s, f32 x, f32 y, f32 z) : CollShape(m, o, 'BOX ', k, s) {
        half.x = x;
        half.y = y;
        half.z = z;
        linked_ends = 0;
        radius = 0.2f + (f32)sqrt(x * x + y * y + z * z);
    }
    // Frame-only form with the default stiffness and skin (collvol's box volume).
    BoxShape(const ValMatrix* m, f32 x, f32 y, f32 z) : CollShape(m, 0, 'BOX ', 50000.0f, 0.2f) {
        half.x = x;
        half.y = y;
        half.z = z;
        linked_ends = 0;
        radius = 0.2f + (f32)sqrt(x * x + y * y + z * z);
    }
    // Unused half-size constructor. The race spin box uses the seven-argument form.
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
        radius = 0.2f + (f32)sqrt(x * x + y * y + z * z);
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
        half.x = w;
        half.y = h;
        half.z = l;
        linked_ends = 0;
        radius = w + (f32)sqrt(half.x * half.x + half.y * half.y + half.z * half.z);
    }
    virtual void Collide(CollShape* other);
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void) { return radius; }
    virtual void DrawDebug(void);
    // Leaves the box's frame and owner untouched when a box or its oriented variant is destroyed.
    virtual ~BoxShape(void) {}
    virtual const ValMatrix* GetFrame(void) const;  // the frame it collides in
    f32 HalfX(void) const { return half.x; }
    f32 HalfY(void) const { return half.y; }
    f32 HalfZ(void) const { return half.z; }
    f32 Rad(void) const { return radius; }
    // Builds a vector of the three local half extents for particle pushes without applying the box frame.
    RVec3 HalfSize(void) const { return RVec3(HalfX(), HalfY(), HalfZ()); }
    RVec3 GetPosition(void);
    // Half extents along the frame's axes.
    RVec3 half;  // offset 0x24
    // Sphere tests use this bound. Walls add half width to the half diagonal. Loaded boxes use the stored radius.
    f32 radius;  // offset 0x30
    // The sphere test skips centers past +Z for mask 1 and -Z for 2. A linkable box matches itself at both ends.
    s32 linked_ends;     // offset 0x34
};

// A box that keeps its own pose (0x44): a copy of the frame's rotation, and its world centre (0x68).
// Adds slot GetPose (that pose).
class OrientedBoxShape : public BoxShape {
public:
    OrientedBoxShape(const ValMatrix* a, const RVec3& c, CollVolume* b, f32 s0, f32 s1, f32 hx, f32 hy, f32 hz);
    virtual void UpdatePosition(void);
    virtual ValMatrix* GetPose(void);
    // Box center in frame coordinates. UpdatePosition rotates this offset and adds the frame position to get pose.pos.
    RVec3 centre;        // offset 0x38
    ValMatrix pose;           // offset 0x44: its own copy of the frame's rotation, and (0x68) its world centre (GetPose)
};

// A ragdoll limb volume ('RAGD'; built by panelvol's strips).
class RagdollShape : public CollShape {
public:
    RagdollShape(const ValMatrix* frame, PSys* strip, CollVolume* owner, f32 r);
    virtual void Collide(CollShape* other);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void) { return radius; }
    virtual void DrawDebug(void);
    void SetParams(f32 r, u32 a, u32 b);
    // Adds to the other shape's radius or box Rad in collision tests. The debug sphere draw has no active caller.
    f32 radius;  // offset 0x24
    // First particle tested against the car group's box. Panels start at zero and the fence override is unused.
    s32 first_particle;     // offset 0x28
    // Exclusive end of the group collision range. Panels use -1 for all particles. No US fence narrows the range.
    s32 particle_end;     // offset 0x2C
    // Particle system supplied by the caller. Box contacts push its particles and polygon tests read their positions.
    PSys* particle_system;     // offset 0x30
};

// A ring ('RING'; vtable __vt__7RingVol): inner radius 0x24, ring width 0x28.
class RingVol : public CollShape {
public:
    RingVol(StaticCollObject* obj, u32 swap);  // from file data, byte-swapped when `swap`
    // Starts a ring with no frame or owner. r locates the cross section's center and w sets its radius.
    RingVol(f32 k, f32 s, f32 r, f32 w) : CollShape(0, 0, 'RING', k, s) {  // trackobj's form
        inner = r;
        ring = w;
    }
    virtual void Collide(CollShape* other);
    virtual void CollideGround(void);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    // Returns the cross-section radius alone. The static ring paths never call this through a volume.
    virtual f32 Radius(void) { return ring; }
    virtual void DrawDebug(void);
    // Radius to the center of the ring's cross section. Collision compares it with the sphere's radial distance.
    f32 inner;  // offset 0x24
    // Radius of the ring's cross section and local Z half extent. Radius returns this value alone.
    f32 ring;   // offset 0x28
};

// A bounding plane: unit normal plus distance.
struct PolyPlane {
    // Local plane normal. The sphere test adds the absolute velocity along it to the signed center distance.
    ValVec3 n;  // offset 0x0
    // Plane offset from the k property. Collision subtracts it from the local center's dot product with the normal.
    f32 d;  // offset 0xC
};

// A rounded edge of a polyhedron volume ("curve": a cylinder around an axis).
struct PolyCurve {
    // Unused origin for radial distance. The test would remove the axial projection, but no US curve entries load.
    ValVec3 center;  // offset 0x0
    // Unused in US data. A curve would subtract the displacement component along this axis before testing radius.
    ValVec3 axis;    // offset 0xC
    // Unused radial limit. A push needs distance above 0.01 and radius minus distance above 0.001.
    f32 radius;    // offset 0x18
};

// A convex polygon volume ('POLY', 0xE0 bytes).
class PolyShape : public CollShape {
public:
    PolyShape(const ValMatrix* a, const PolyPlane* planes, s32 n, const RVec3* lo, const RVec3* hi, f32 f1, f32 f2);
    PolyShape(const ValMatrix* id, const char* name, f32 s0, f32 s1);  // from the named .val table (trackobj)
    virtual void Collide(CollShape* other);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    RVec3 lo;        // offset 0x24: bounds
    // Unused: no shipped table has an "extents" node, so no PolyShape is built. Box max corner, in shape axes.
    RVec3 hi;        // offset 0x30
    // Local planes tested in order up to n. The shape can copy them or build them from plane children.
    PolyPlane planes[8];  // offset 0x3C
    s32 n;           // offset 0xBC: planes
    // No US polyhedron loads curve children. The sphere test skips this array after testing the planes.
    PolyCurve curves[1];  // offset 0xC0
    s32 num_curves;         // offset 0xDC: curves
};

// The collision mesh used by the track and by mesh shapes (pmesh.cpp).
struct PCell;
struct PTri;
// Collision mesh referenced by MeshShape. Sphere and ray tests use its arrays
// of cells, triangles and vertices.
// PMesh::verts: the vertex table; SwapPMesh points it into the file data and swaps it; triangles index it.
// PMesh::tris: the triangle table after the vertices (SwapPMesh); each cell's first..end range indexes it.
// PMesh::cells: the cell table right after the header (SwapPMesh); tests skip cells by centre and radius.
// PMesh::numCells: cells in the table; SwapPMesh steps past them to the vertices, the mesh tests loop to it.
// PMesh::numVerts: vertices; SwapPMesh steps past and swaps them, and MeshShape bounds itself by them.
// PMesh::numTris: triangles; SwapPMesh swaps them, the wireframe draw loops to it (tests go by cell ranges).
struct PMesh {
    PCell* cells;    // offset 0x0
    s32 numCells;    // offset 0x4
    ValVec3* verts;    // offset 0x8
    s32 numVerts;    // offset 0xC
    PTri* tris;      // offset 0x10
    s32 numTris;     // offset 0x14
};

// A mesh volume ('PMSH'; built from a named mesh by obstacles, or from file data); owns its mesh
// at 0x24.
class MeshShape : public CollShape {
public:
    MeshShape(const ValMatrix* id, const char* name, CollVolume* owner);  // from the named mesh (0x40 bytes)
    MeshShape(StaticCollObject* obj, u32 swap);  // from file data; the mesh is built in place at 0x40
    virtual ~MeshShape(void);
    virtual void Collide(CollShape* other);
    virtual int IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal);
    virtual void GetBounds(RVec3* lo, RVec3* hi) const;
    virtual f32 Radius(void);
    virtual void DrawDebug(void);
    PMesh* mesh;  // offset 0x24: its mesh (built in place at 0x40 from file data)
    RVec3 min;  // offset 0x28: the mesh's bounds
    // High corner of the vertex bounds. Radius takes the greater distance from the origin to min or max.
    RVec3 max;  // offset 0x34
};

// A static world object with a collision volume (built by the constructor, or from file data):
// pose 0x04, its collision shape 0x3C (sol bounds and deletes it through it), the next object 0x44. Not a CollShape.
// Declared last, as in sphcoll.
class StaticCollObject : public SurfBody {
public:
    StaticCollObject(bool swap, u8* vol);  // from file data; its volume is built in place at vol
    StaticCollObject(u32 a, u32 b, CollShape* s, const ValMatrix* f, ValueNode* node);  // trackobj's solid objects
    // Does not delete the shape. FreeSolTable removes the static object and deletes the shape first.
    virtual ~StaticCollObject(void) {}
    // Returns the parameter node, null for file objects. The only query is in an unused surface-change event.
    virtual ValueNode* Desc(void) { return node; }
    virtual const char* DynoName(void);
    // Unused position query. Exposes the static object's own pose origin by writable pointer.
    virtual RVec3* Position(void) { return &pose.pos; }
    virtual int IsEnabled(void) { return enabled; }
    // Posts physics event 0xC with the object id and new setting only when enabled changes, then stores it.
    virtual void SetEnabled(u32 on) { SetStaticCollEnabled(this, on); }
    // Forwards the surface to the collision shape if one is attached.
    virtual void SetSurface(int surface) {
        if (shape) {
            shape->SetSurface(surface);
        }
    }
    // Returns the shape's surface, or -1 when the object has no shape.
    virtual s32 GetSurface(void) {
        if (shape) {
            return shape->surface;
        }
        return -1;
    }
    virtual u32 GetEventId(void) { return event_id; }
    virtual void SetEventId(u32 id) { event_id = id; }
    void DropToGround(void);
    void NotifyAdded(void);
    void NotifyRemoved(void);
    void OnCarHit(const RVec3* contact_point, void* car, const RVec3* impulse);
    // The object's pose, its shapes' frame. For spheres and tubes DropToGround makes its height follow ground morphs.
    ValMatrix pose;     // offset 0x4
    // Never above 0 in the US game: track.sol solids have 0, placed objects and walls -1, trees and pickups their
    // negative handles (treehit and betarace read them back), and SetEventId runs only in actseq's "surfchange"
    // event, which no US data has. So no hit ever starts a soevent.
    s32 event_id;            // offset 0x34, the scripted event it starts when hit (soevent)
    // Object identifier sent with a visibility change and used to match the static object.
    u32 id;                 // offset 0x38
    // The file constructor builds the tagged shape in the supplied storage. An unknown tag leaves this null.
    CollShape* shape;        // offset 0x3C
    // Gates collision tests and car hits. On change SetStaticCollEnabled tries to queue event 0xC before the store.
    u8 enabled;                  // offset 0x40
    u8 pad41[0x44 - 0x41];
    // Previous head of the static collision list. The table builder follows the links from newest to oldest.
    StaticCollObject* next;  // offset 0x44
    ValueNode* node;         // offset 0x48: its parameters (0: built from file data)
};

void FindSphereMeshContacts(PMesh* mesh, const ValVec3* pos, RVec3* out, int* count, const ValMatrix* mesh_frame,
                            f32 radius);
int RaycastPMesh(PMesh* mesh, const ValVec3* org, const ValVec3* dir, f32* t, ValVec3* nrm);
void SwapPMesh(PMesh* mesh);
PMesh* LoadPMesh(const char* name);
void ReleasePMesh(PMesh* mesh);
void DrawPMeshWireframe(PMesh* mesh, const ValMatrix* xf);
void AddSpherePart(CollShape* grp, const RVec3& center, const RVec3& mat, f32 sphere_radius, f32 stiffness, f32 skin,
                   f32 m, f32 im); // adds a sphere to a group
void SetSphereGroupBox(CollShape* grp, OrientedBoxShape* box);  // sets the group's box

#endif
