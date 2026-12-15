// Physics collision (0x801E1F8C-0x801E2C1C): pairs the physics objects of the frame against each other
// (through the PhobList grid) and against the two static collision trees (the track's track.sol
// and one supplied by the game), and casts rays against the same ("PhysCollideCheckRay"), falling
// back to a slow test of every object for near-horizontal rays. Names are guesses apart from the
// message and the file name.
// CollidePhobs runs from phystask's tick. Talks to: phoblist, sphcoll, phystask, aiobst.
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
#include "game/solgroup.h"
#include <revolution/MTX/vec.h>
#include "game/collshape.h"
#include "game/collvol.h"
#include "game/mathutil.h"



#include "game/phobnode.h"

typedef int (*RayFilter)(s32 id);

struct RayQuery {
    RVec3 from;         // offset 0x0
    RVec3 dir;          // offset 0xC
    f32* t;            // offset 0x18
    u8 hit;            // offset 0x1C
    RayFilter filter;  // offset 0x20
};

extern "C" {
void FindCellNeighbors(PhobCell** out, int* n, const RVec3* pos);
SolGroup* LoadSolFile(const char* name);
void NotifySolGroupAdded(SolGroup* group);
void EnableAllStaticColl(SolGroup* group);
void InitAiObstacles(SolGroup** groups, int n);
int RaycastTrackMesh(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal, s32* surf);  // terrain
extern s32 gPhysicsFrame;  // frame counter
}

u8 gTrackCollisionActive;      // collision active
SolGroup* gTrackSolGroup;  // track.sol
SolGroup* gGameSolGroup;  // game-supplied

extern "C" {

static inline void CollideShapes(CollVolume* volume, CollShape* shape) {
    int j;
    for (j = 0; j < volume->nAdded; j++) {
        volume->sub[j]->Collide((u8*)shape);
    }
}

void CollideVolumes(CollVolume* volume, CollVolume* other_volume) {
    CollShape* shape;
    int j;
    int i;
    if (volume->nAdded && volume->Shape(0)->surface == 0x72 && other_volume->nAdded && other_volume->Shape(0)->surface == 0x72) {
        return;
    }
    for (i = 0; i < other_volume->nAdded; i++) {
        CollideShapes(volume, other_volume->Shape(i));
    }
}

void collide_static_shape_with_volume(CollShape* shape, CollVolume* volume) {
    CollideShapes(volume, shape);
}

void ProcessRayCollision(CollShape* shape, RayQuery* query) {
    if (!query->filter || query->filter(shape->surface)) {
        RVec3 n;
        if (shape->IntersectRay(&query->from, &query->dir, query->t, &n)) {
            query->hit = 1;
        }
    }
}

void LoadTrackSolution(void) { gTrackSolGroup = LoadSolFile("track.sol"); }

void SetGameSolGroup(SolGroup* group) { gGameSolGroup = group; }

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

void EnableTrackCollision(void) {
    if (gTrackSolGroup) {
        EnableAllStaticColl(gTrackSolGroup);
    }
    if (gGameSolGroup) {
        EnableAllStaticColl(gGameSolGroup);
    }
}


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

int PhysCollideCheckRay(const RVec3* from, const RVec3* to, RVec3* outPos, RVec3* outNormal, s32* outSurf, CollVolume** outBody,
                CollVolume** list, int n, RayFilter filter) {
    RVec3 d;
    d.x = to->x - from->x;
    d.y = to->y - from->y;
    d.z = to->z - from->z;
    f32 len = PSVECMag(&d);
    f32 inv = 1.0f / MaxF(0.01f, len);
    RVec3 dir;
    dir.x = d.x * inv;
    dir.y = d.y * inv;
    dir.z = d.z * inv;
    f32 t = PSVECDotProduct(&dir, &d);
    int hit = 0;
    *outBody = 0;
    if ((f32)__fabs(dir.y) > 0.9f) {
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
        outPos->x = from->x + dir.x * tt;
        outPos->y = from->y + dir.y * tt;
        outPos->z = from->z + dir.z * tt;
    }
    return hit;
}

}  // extern "C"
