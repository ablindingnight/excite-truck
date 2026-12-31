#ifndef GAME_PSYS_H
#define GAME_PSYS_H
// PSys steps linked particles and relaxes their constraints. Body simulation
// can supply forces. The driver model and fence ropes read back the resulting points.

#include "game/rmtx.h"

// Particle systems for ropes, ragdolls and flapping parts.
struct PStick;
struct PAnchor;
struct PLink;
struct PanelVert;
struct PEdgeDesc;
struct PPinDesc;
struct PSysDesc;

// Particle simulation behind PSysObj. Owns storage for particle motion,
// masses, collision radii and stick, anchor and link constraints.
class PSys {
public:
    PSys(int nPart, int nStick, int nAnchor, int nLink);
    ~PSys(void);
    // Returns a read-only reference to particle i in the current position array without a bounds check.
    const RVec3& Pos(int i) const { return pos[i]; }
    // Reports the current particle count for the output point list, independently of the allocated capacity.
    s32 Count(void) const { return nPart; }
    void Integrate(void);
    void ResetAccel(void);
    void RelaxConstraints(void);
    void Step(void);
    void Init(int vertex_count, const PanelVert* vertices, int edge_count, const PEdgeDesc* edges, int pin_count,
              const PPinDesc* pins);
    void InitFromDesc(const PSysDesc* desc, const void* owner);
    // One step under gravity and a push, with the ground plane at ground_org facing ground_up; the last vector is
    // unused. The first one also copies the points out.
    void StepAndGetPoints(RVec3* out, s32* point_count, const RVec3& ground_org, const RVec3& ground_up,
                          const RVec3& push, const RVec3&);
    void StepWithForce(const RVec3& ground_org, const RVec3& ground_up, const RVec3& push, const RVec3&);
    // Pushes particles [first, last) out of a moving box.
    void PushFromBox(const ValMatrix* box_frame, const RVec3& half, const RVec3& vel, const RVec3& spin, int first,
                     int last, RVec3* center, RVec3* push);
    void GetParticles(s32* part_count, RVec3** out_pos, RVec3** out_old);
    void DrawSticks(const ValMatrix* draw_frame);

    // Owns the single allocation partitioned into particle and constraint arrays. The destructor frees it as a unit.
    u8* mem;            // offset 0x0
    // Copy of the particle capacity. Storage uses the constructor argument and AddPart uses nPart. This copy is never
    // read.
    s32 maxPart;        // offset 0x4
    // Copy of the stick capacity. Allocation uses the argument and AddStick uses nStick. This copy is never read.
    s32 maxStick;       // offset 0x8
    // Copy of the anchor capacity. The constructor sizes the array from its argument and never reads this copy again.
    s32 maxAnchor;      // offset 0xC
    // Copy of the link capacity. Allocation and the optional link pointer use the argument. This copy is never read.
    s32 maxLink;        // offset 0x10
    // AddPart takes the next particle index and increments this count. Init and InitFromDesc start again at zero.
    s32 nPart;          // offset 0x14
    // AddStick appends at this index and increments it. Init and InitFromDesc clear the count before rebuilding
    // constraints.
    s32 nStick;         // offset 0x18
    // Anchors in use: one per pin, added by InitFromDesc or by Init (AddAnchorAt); RelaxConstraints applies them.
    s32 nAnchor;        // offset 0x1C
    // Links in use: AddLink appends one per descriptor link (InitFromDesc); RelaxConstraints applies them.
    s32 nLink;          // offset 0x20
    // Current particle positions (nPart in use), carved from the block the constructor allocates.
    RVec3* pos;         // offset 0x24
    // Previous particle positions. Integration saves the old position here and velocity setup backs up by v / 60.
    RVec3* old;         // offset 0x28
    // Per-particle acceleration. ResetAccel copies gravity. Integrate adds acceleration times dt squared to position.
    RVec3* acc;         // offset 0x2C
    // Per-particle radii subtracted from ground clearance and added to the box test extents.
    f32* collision_radii;           // offset 0x30
    // Particle masses. Link and stick corrections weight each end by the other end's mass (0.01 if this end is fixed).
    f32* particle_masses;           // offset 0x34
    // Each particle starts at one. Anchoring it sets zero, which excludes it from BoxPush.
    s32* free;          // offset 0x38
    // ResetAccel starts every particle at this acceleration, directed down the Y axis.
    RVec3 gravity;      // offset 0x3C
    // Distance constraints between particle pairs. A slack stick corrects only positive stretch.
    PStick* sticks;     // offset 0x48
    // Each enabled anchor snaps its particle to the transformed local point before links and sticks on both passes.
    PAnchor* anchors;   // offset 0x4C
    // Optional particle links. Each correction uses the separation projected onto the link's rotated axis.
    PLink* links;       // offset 0x50
    // Fixed at 1/60 second. Integration adds acceleration times its square to the damped position extrapolation.
    f32 dt;             // offset 0x54
    // Ground plane origin. Collision uses height along up from here minus the particle radius.
    RVec3 org;          // offset 0x58
    // Ground normal for particle collision ((0, 1, 0) at first); each step takes the caller's ground_up.
    RVec3 up;           // offset 0x64
};

class PSysObj : public PSys {
public:
    // Passes all four capacities to PSys, including the link count that only the descriptor factory supplies.
    PSysObj(int nPart, int nStick, int nAnchor, int nLink) : PSys(nPart, nStick, nAnchor, nLink) {}
    // Leaves the shared particle and constraint storage to the PSys base destructor.
    ~PSysObj(void) {}
};

// A distance constraint between two particles in a PSys::Init mesh.
struct PEdgeDesc {
    // First particle index for AddStick. The two indexed positions determine the distance before adding extra.
    s32 a;      // offset 0x0
    // Second particle index for AddStick. Obstacle edges use the preceding vertex and car springs use the odd index.
    s32 b;      // offset 0x4
    // Added to the starting distance to get the stick's rest length. A negative value shortens it.
    f32 extra;  // offset 0x8
    f32 stiff;  // offset 0xC: negative = slack
};

// A particle's initial position, mass and collision radius.
struct PanelVert {
    // Leaves position, mass and collision radius for the aerial or panel builder. No shipped fence uses this path.
    PanelVert(void) {}
    // Copies the joint point, mass and collision radius. Both driver limb arrays pass 1 for mass and radius.
    PanelVert(const ValVec3& p, f32 m, f32 r) : pos(p), mass(m), collision_radius(r) {}
    RVec3 pos;  // Init takes this point as given. InitFromDesc transforms it by the owner first.
    f32 mass;  // For a link or stick, this mass weights the other end's correction when that end is free.
    // The ground test subtracts this radius. For free particles BoxPush adds it and 10 in to each half extent.
    f32 collision_radius;
};

// A particle anchored to a moving frame; a null point uses the particle position.
struct PPinDesc {
    s32 idx;  // Particle to pin. AddAnchor clears free[idx] so BoxPush skips it.
    // Anchor frame for Init. InitFromDesc uses the owner instead.
    const ValMatrix* mtx;
    // In a car mesh this starts as a vertex number. FixMeshHeaders points it at that vertex's position.
    const ValVec3* at;
};

// Two particles pulled together along an axis of a moving frame.
struct PLink {
    // First particle index. If this particle is fixed, its correction uses 0.01 for the other particle's weight.
    s32 a;      // offset 0x0
    // Second particle index. If this particle is fixed, its correction uses 0.01 for the first particle's weight.
    s32 b;      // offset 0x4
    // Scale copied from the mesh for the mass-weighted correction along the link's rotated axis.
    f32 c;      // offset 0x8
    // Local link axis. The solver projects particle separation onto this axis after rotating it by the owner.
    RVec3 d;    // offset 0xC
    // Points to the car's world frame. Each relaxation pass rotates the link axis before projecting the gap onto it.
    const ValMatrix* g;    // offset 0x18
};

// The descriptor prefix of a loaded CarMesh.
// PSysDesc::pins: vertex indices on file, then pointers to their positions (FixMeshHeaders); InitFromDesc pins each.
// PSysDesc::edges: the edge records (FixMeshHeaders relocates and swaps them); InitFromDesc makes a stick of each.
// PSysDesc::links: the link records (FixMeshHeaders relocates and swaps them); InitFromDesc adds each as a link.
struct PSysDesc {
    // Panel vertex array relocated from a mesh offset. Pin indices become pointers to positions in this array.
    PanelVert* verts;   // offset 0x0
    PEdgeDesc* edges;   // offset 0x4
    PPinDesc* pins;     // offset 0x8
    PLink* links;       // offset 0xC
    // Number of particles to allocate from panel vertices. A mesh with none gets no body particle system.
    s32 nVerts;         // offset 0x10
    // Sets stick capacity and the number of edge records to swap and turn into sticks.
    s32 nEdges;         // offset 0x14
    // Sizes the anchor array and counts mesh pins to fix up and attach to the owner frame.
    s32 nPins;          // offset 0x18
    // Directional link capacity and record count. A mesh with particles can still have zero links.
    s32 nLinks;         // offset 0x1C
};

void PSysBegin(void);
void PSysEnd(void);
PSysObj* CreatePSysObj(int nPart, int nStick, int nAnchor);
PSysObj* CreatePSysObjFromDesc(const PSysDesc* desc);
void DeletePSysObj(PSysObj* sys);
void SetPanelVelocity(PSys* sys, const RVec3* vel, const RVec3* center, const RVec3* avel);

#endif
