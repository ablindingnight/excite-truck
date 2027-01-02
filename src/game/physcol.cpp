// Collision checks for Excite Race, Challenge, Versus and Tutorial. Replays run the simulation again.
// 1. Each unpaused tick, after driver input and before stepping bodies, CollidePhobs updates the shapes of active
//    rigid bodies. For each body with shapes it looks in the 20 m grid cells within 9.6 m in X and Z and on the
//    large-body list. Address order prevents duplicate active pairs. The game skips a pair if both bodies'
//    first shapes use surface 114, the surface assigned to obstacles that follow a path.
// 2. It then tests that body against enabled solids in track.sol and the group built by trackobj.cpp (trees, walls,
//    pickups and placed objects). In each tree it visits the root and one branch down to the body's X,Z position.
//    The shapes handle contact (sphcoll.cpp). Ground height field contacts are separate. Race resets enable both
//    groups again. At setup both groups also go to the AI obstacle builder. Cleanup releases them.
// Rays find heights for camera tracking and bridge respawns, and room on each side for a single-view crash orbit.
// PhysCollideCheckRay uses nearby cells and trees for steep rays (absolute vertical direction above 0.9), otherwise
// the active list and all enabled solids. A quadtree hit can change the hit point alone. Callers use just the point.
// RaycastTrackMesh runs but does nothing (no track.msh in the US). The meshes inside track.sol still count.
// Talks to: phoblist, sphcoll, phystask, aiobst, camfov, deity, racerslot.
#include "game/sphcoll.h"
#include "game/physics.h"
#include "game/common.h"
#include "game/physcol.h"
#include "game/phoblist.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
#include "game/solgroup.h"
#include <revolution/MTX/vec.h>
#include "game/collshape.h"
#include "game/collvol.h"
#include "game/mathutil.h"
#include "game/aiobst.h"



#include "game/phobnode.h"
#include "game/vec3_inl.h"

typedef int (*RayFilter)(s32 id);

// A ray for the static collision trees. IntersectRay can reduce *t, the limit along dir. The optional filter
// accepts a surface id. Only the distance limit and hit flag come back from this walk.
struct RayQuery {
    RVec3 from;         // offset 0x0
    RVec3 dir;          // offset 0xC
    f32* t;            // offset 0x18
    u8 hit;            // offset 0x1C
    RayFilter filter;  // offset 0x20
};


// Written at start and release, never read. The group pointers and each solid's enabled flag govern the tests.
u8 gTrackCollisionActive;      // collision active
SolGroup* gTrackSolGroup;  // track.sol
SolGroup* gGameSolGroup;  // game-supplied

// Calls Collide on each of the volume's nAdded shapes with the supplied shape.
static inline void CollideShapes(CollVolume* volume, CollShape* shape) {
    int j;
    for (j = 0; j < volume->nAdded; j++) {
        volume->sub[j]->Collide(shape);
    }
}

// Tries the added shapes against one another unless both first surfaces are 114 (0x72, magic_concrete in
// surftype.cpp, also set by obstacles.cpp for path followers).
void CollideVolumes(CollVolume* volume, CollVolume* other_volume) {
    int i;
    if (volume->nAdded && volume->Shape(0)->surface == 0x72 && other_volume->nAdded &&
        other_volume->Shape(0)->surface == 0x72) {
        return;
    }
    for (i = 0; i < other_volume->nAdded; i++) {
        CollideShapes(volume, other_volume->Shape(i));
    }
}

// Calls Collide on each shape in the volume with the supplied static shape.
void collide_static_shape_with_volume(CollShape* shape, CollVolume* volume) {
    CollideShapes(volume, shape);
}

// QuadRay tests enabled shapes that pass the optional surface filter.
// A hit sets the query flag. The normal stays local.
void ProcessRayCollision(CollShape* shape, RayQuery* query) {
    if (!query->filter || query->filter(shape->surface)) {
        RVec3 n;
        if (shape->IntersectRay(&query->from, &query->dir, query->t, &n)) {
            query->hit = 1;
        }
    }
}

// Loads track.sol and saves its collision group for track queries.
void LoadTrackSolution(void) { gTrackSolGroup = LoadSolFile("track.sol"); }

// Stores the collision group built from track objects alongside the track file's group.
void SetGameSolGroup(SolGroup* group) { gGameSolGroup = group; }

// Sets the active flag, calls NotifySolGroupAdded on the track and game groups and passes them to InitAiObstacles.
void StartTrackCollision(void) {
    gTrackCollisionActive = 1;
    SolGroup* group[2];
    group[0] = gTrackSolGroup;
    group[1] = gGameSolGroup;
    for (u32 i = 0; i < 2; i++) {
        NotifySolGroupAdded(group[i]);
    }
    InitAiObstacles(group, 2);
}

// Clears gTrackCollisionActive and releases the track and game SolGroups (each when set), setting both to 0.
void ReleaseSolGroups(void) {
    gTrackCollisionActive = 0;
    if (gTrackSolGroup) {
        gTrackSolGroup->release(gTrackSolGroup);
        gTrackSolGroup = 0;
    }
    if (gGameSolGroup) {
        gGameSolGroup->release(gGameSolGroup);
        gGameSolGroup = 0;
    }
}

// ResetRacePhysics enables static collisions in both the track and game groups if present.
void EnableTrackCollision(void) {
    if (gTrackSolGroup) {
        EnableAllStaticColl(gTrackSolGroup);
    }
    if (gGameSolGroup) {
        EnableAllStaticColl(gGameSolGroup);
    }
}


// Walks the group's quadtree down to the volume's position (scaled by 10), colliding the
// enabled objects of each node on the way.
static inline void QuadCollide(SolGroup* group, CollVolume* volume, f32 scale) {
    int x = (int)(scale * volume->mtx.pos.x);
    int z = (int)(scale * volume->mtx.pos.z);
    int minX = -40000000;
    int minZ = -40000000;
    int maxX = 40000000;
    int maxZ = 40000000;
    int node = 0;
    for (;;) {
        QuadNode* nd = &group->nodes[node];
        int end = nd->end;
        for (int k = nd->first; k < end; k++) {
            StaticCollObject* obj = group->items[group->index[k]];
            if (obj->enabled) {
                collide_static_shape_with_volume(obj->shape, volume);
            }
        }
        node = nd->child;
        if (!node) {
            break;
        }
        int mx = (minX + maxX) >> 1;
        int mz = (minZ + maxZ) >> 1;
        if (z <= mz) {
            maxZ = mz;
            if (x <= mx) {
                maxX = mx;
            } else {
                minX = mx;
                node += 1;
            }
        } else {
            minZ = mz;
            if (x <= mx) {
                maxX = mx;
                node += 2;
            } else {
                minX = mx;
                node += 3;
            }
        }
    }
}

// Updates the listed bodies' added shapes first. Each body with shapes then tries grid neighbours at higher
// addresses and any inactive neighbours, then both static trees. CollideVolumes can still skip a pair (see above).
void CollidePhobs(CollVolume** list, int n) {
    for (int i = 0; i < n; i++) {
        CollVolume* p = list[i];
        for (int j = 0; j < p->nAdded; j++) {
            p->Shape(j)->UpdatePosition();
        }
    }
    f32 scale = 10.0f;
    for (int i = 0; i < n; i++) {
        CollVolume* p = list[i];
        if (p->nAdded > 0) {
            int nc = 5;
            PhobCell* cells[5];
            FindCellNeighbors(cells, &nc, &p->mtx.pos);
            PhobIter it(cells);
            int k;
            for (k = 0; k < nc; it.w++, k++) {
                for (it.nd = (*it.w)->head; it.nd; it.nd = it.nd->next) {
                    it.p = it.nd->phob;
                    if (p < it.p || !it.p->IsActive()) {
                        CollideVolumes(p, it.p);
                    }
                }
            }
            if (gTrackSolGroup) {
                QuadCollide(gTrackSolGroup, p, scale);
            }
            if (gGameSolGroup) {
                QuadCollide(gGameSolGroup, p, scale);
            }
        }
    }
}

// Same walk as QuadCollide, for a ray starting at from.
static inline void QuadRay(SolGroup* group, const RVec3* from, RayQuery* query, f32 scale) {
    int x = (int)(scale * from->x);
    int z = (int)(scale * from->z);
    int minX = -40000000;
    int minZ = -40000000;
    int maxX = 40000000;
    int maxZ = 40000000;
    int node = 0;
    for (;;) {
        QuadNode* nd = &group->nodes[node];
        int end = nd->end;
        for (int k = nd->first; k < end; k++) {
            StaticCollObject* obj = group->items[group->index[k]];
            if (obj->enabled) {
                ProcessRayCollision(obj->shape, query);
            }
        }
        node = nd->child;
        if (!node) {
            break;
        }
        int mx = (minX + maxX) >> 1;
        int mz = (minZ + maxZ) >> 1;
        if (z <= mz) {
            maxZ = mz;
            if (x <= mx) {
                maxX = mx;
            } else {
                minX = mx;
                node += 1;
            }
        } else {
            minZ = mz;
            if (x <= mx) {
                maxX = mx;
                node += 2;
            } else {
                minX = mx;
                node += 3;
            }
        }
    }
}

// Returns 1 and writes the hit point on success. With |dir.y| > 0.9 the tree walk starts at the ray origin's X,Z
// and leaves normal, surface and body alone even if it beats a body hit. Otherwise a static hit writes the normal
// and surface and clears the body. The final track mesh call always misses (see top).
int PhysCollideCheckRay(const RVec3* from, const RVec3* to, RVec3* outPos, RVec3* outNormal, s32* outSurf,
                        CollVolume** outBody, CollVolume** list, int n, RayFilter filter) {
    RVec3 d;
    SubtractVec3(&d, *to, *from);
    f32 len = PSVECMag(&d);
    f32 inv = 1.0f / MaxF(0.01f, len);
    RVec3 dir;
    ScaleVector(&dir, d, inv);
    f32 t = PSVECDotProduct(&dir, &d);
    int hit = 0;
    *outBody = 0;
    if (FAbs(dir.y) > 0.9f) {
        int nc = 5;
        PhobCell* cells[5];
        FindCellNeighbors(cells, &nc, from);
        PhobIter obj(cells);
        int k;
        for (k = 0; k < nc; obj.w++, k++) {
            for (obj.nd = (*obj.w)->head; obj.nd; obj.nd = obj.nd->next) {
                obj.p = obj.nd->phob;
                if (obj.p && obj.p->IsActive()) {
                    for (int j = 0; j < obj.p->nAdded; j++) {
                        CollShape* s = obj.p->Shape(j);
                        s32 id = s->surface;
                        if (!filter || filter(id)) {
                            if (s->IntersectRay(from, &dir, &t, outNormal)) {
                                *outSurf = id;
                                hit = 1;
                                *outBody = obj.p;
                            }
                        }
                    }
                }
            }
        }
        // Quadtree hits can shorten the ray without replacing the reported normal, surface or body
        SolGroup* g[2];
        g[0] = gTrackSolGroup;
        g[1] = gGameSolGroup;
        RayQuery q;
        q.from = *from;
        q.dir = dir;
        q.t = &t;
        q.hit = hit;
        q.filter = filter;
        f32 scale = 10.0f;
        for (u32 i = 0; i < 2; i++) {
            if (g[i]) {
                QuadRay(g[i], from, &q, scale);
            }
        }
        hit = q.hit;
    } else {
        // Runs but does nothing. DebugVPrint in log.cpp is empty.
        DebugPrint("physcollide: using slow PhysCollideCheckRay path %08x", gPhysicsFrame);
        for (int i = 0; i < n; i++) {
            CollVolume* p = list[i];
            if (p && p->IsActive()) {
                for (int j = 0; j < p->nAdded; j++) {
                    CollShape* s = p->Shape(j);
                    s32 id = s->surface;
                    if (!filter || filter(id)) {
                        if (s->IntersectRay(from, &dir, &t, outNormal)) {
                            *outSurf = id;
                            hit = 1;
                            *outBody = p;
                        }
                    }
                }
            }
        }
        // The slow path bypasses the surface filter for both static groups
        SolGroup* g[2];
        g[0] = gTrackSolGroup;
        g[1] = gGameSolGroup;
        for (u32 i = 0; i < 2; i++) {
            if (g[i]) {
                for (int k = 0; k < g[i]->count; k++) {
                    StaticCollObject* obj = g[i]->items[k];
                    if (obj->enabled) {
                        if (obj->shape->IntersectRay(from, &dir, &t, outNormal)) {
                            hit = 1;
                            *outSurf = obj->shape->surface;
                            *outBody = 0;
                        }
                    }
                }
            }
        }
    }
    s32 surf;
    if (RaycastTrackMesh(from, &dir, &t, outNormal, &surf)) {
        *outSurf = surf;
        hit = 1;
        *outBody = 0;
    }
    if (hit) {
        f32 tt = t;
        AddScaledVec3(outPos, *from, dir, tt);
    }
    return hit;
}
