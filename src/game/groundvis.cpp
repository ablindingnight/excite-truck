// Ground visibility: sets up and tears down the terrain subsystems, keeps the active ground set, has the fan
// cells' visibility masks filled in when the track has no faninfo.fnf (FanInfoSetVisibilityMasks), and each
// frame walks the terrain quadtree to build the visible ground's triangle fans and queue its skag objects.
// Talks to: gmat, xlobj, objplace, tree, faninfo, mrender.
#include "game/objplace.h"
#include "game/shadowvol.h"
#include "game/xlobj.h"
#include "game/world.h"
#include "game/trackobj.h"
#include "game/heightfld.h"
#include "game/boats.h"

struct UMat;
#include "game/terrpick.h"
#include "game/preload.h"
#include "game/swlmap.h"
#include "game/water.h"
#include "game/mem.h"
#include <revolution/MTX/vec.h>
#include <string.h>
#include "game/valmatrix_mul.h"
#include "game/plainvec.h"
#include "game/common.h"
#include "game/roadopac.h"
#include "game/lweight.h"
#include "game/gndtex.h"
#include "game/kernel.h"
#include "game/res.h"
#include "game/ground.h"
#include "game/umat.h"
#include "game/gmat.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/sunelev.h"
#include "game/faninfo.h"
#include "game/tree.h"
#include "game/skagbag.h"
#include "game/groundvis.h"
#include "game/raceopts.h"
#include <revolution/MTX.h>
#include "game/rvec.h"
#include <math.h>
#include "game/efxman.h"
// Cell size in world units.
const f32 gGroundCellSize = 2;

// A quadtree node waiting to be visited.
struct GroundNode {
    // Centre in ground cells of 2 world units; x and y map to world x and z.
    s16 x;      // offset 0x0
    s16 y;      // offset 0x2
    // Side in cells, 1024 at the root; negative marks an entry the walk skips.
    s16 size;   // offset 0x4
    // Corner (0..3) the centre vertex morphs from while blend is under 0.6.
    s16 morph_corner;   // offset 0x6
    // LOD morph from the split of the parent: 0 just split, 1 full detail.
    f32 blend;     // offset 0x8
    u16* edge[4];  // offset 0xC: vertex ids along each side (0xFFFF = not computed, 0xFFFE = skipped)
};

struct GroundStack {
    s32 count;             // offset 0x0
    GroundNode nodes[64];  // offset 0x4
    // Pops the top quadtree node from the traversal stack.
    GroundNode& Pop(void) { return nodes[--count]; }
};

#include "game/scopetimer.h"
#include "game/mathutil.h"
#include "game/sky.h"
#include "game/terchunk.h"

u32 AddGMatVertex(GMat* g, const ValVec3* v);

// tree.cpp
void InitTrees(void);
void LoadTrees(void);
void FreeTrees(void);
void DrawTrees(void);
void UpdateAndDrawTrees(void);


UMat* gActiveGroundSet;   // active ground set
GMat* gGroundMaterial;          // terrain
SetPlacer* gGroundSetPlacer;          // objects
s32 gWaterLayerThreshold;
u8 gHasSwellMap;           // has a swell map
u8 crystalMode;           // crystal mode
s32 waterLayer = -1;     // water layer
u16* gGroundWeightTable;         // the quadtree walk's edge vertex ids (AllocGroundWeightTable)
s32 gGroundViewQuadrant;          // view quadrant
f32 gGroundDistanceBias;

static GroundStack gGroundNodeStack;
static s32 gGroundEdgeOffsets[40];  // start of each size level's block in gGroundWeightTable
// One side of the view cone: the tangent and secant of its half angle.
struct ViewCone {
    f32 tanHalf;  // offset 0x0
    f32 secHalf;  // offset 0x4
    // Is the distance a of a node from the view plane through this axis inside the cone?
    int Holds(f32 a, f32 depth, f32 pad, f32 radius, f32 k) const {
        f32 t = depth * tanHalf;
        if (0.0f > t) {
            t = 0.0f;
        }
        f32 m = pad + radius * k;
        return a <= t + m * secHalf;
    }
};

// The camera as the quadtree walk sees it.
struct GroundView {
    ValMatrix cam;  // offset 0x0
    ViewCone coneSide;  // offset 0x30
    ViewCone coneUp;    // offset 0x38
    f32 znear;        // offset 0x40
    f32 zfar;         // offset 0x44
};

static f32 gGroundLodDistances[8];      // LOD switch distances
static GroundView gGroundView;

void FreeU16Array(u16** p);

// Forward declarations for the inline quadtree helpers below.
void AllocGroundWeightTable(int n);
void FreeU16Array(u16** p);
void SetGroundCameraQuadrant(const ValMatrix* cam);
f32 GetHorizontalDistance(const ValVec3* a, const ValVec3* b);
void DrawGroundObjects(void);
void LoadXLObjects(void);
void SetGroundLightColors(void);
void ApplyActiveGroundSet(void);

// Size level of a node of size n: log2(n) for powers of two, from the float exponent; picks its edge block
// and LOD distance.
static inline int SizeLevel(int n) {
    if (n >= 2) {
        union {
            f32 f;
            u32 u;
        } v;
        v.f = n;
        return ((v.u >> 23) & 0x7F) + 1;
    }
    return 0;
}

void LerpVec3(ValVec3* out, const ValVec3* a, const ValVec3* b, f32 t);

// BuildVisibleGround checks depth and both padded view cones here.
// A node that passes also gets its horizontal distance from the camera.
static inline int NodeVisible(const ValVec3* center, f32 radius, f32 k, f32* dist) {
    // How far outside each cone a node may still lie and count as seen.
    f32 padUp = 40.0f;
    f32 padSide = 18.0f;
    ValVec3 d;
    SubtractVec3(&d, *center, gGroundView.cam.pos);
    f32 depth = PSVECDotProduct(&d, &gGroundView.cam.rot.z);
    f32 r = radius * k;
    if (depth + r < gGroundView.znear || depth - r > gGroundView.zfar) {
        return 0;
    }
    f32 ax = AbsD(PSVECDotProduct(&d, &gGroundView.cam.rot.x));
    if (gGroundView.coneSide.Holds(ax, depth, padSide, radius, k)) {
        f32 ay = AbsD(PSVECDotProduct(&d, &gGroundView.cam.rot.y));
        if (gGroundView.coneUp.Holds(ay, depth, padUp, radius, k)) {
            *dist = GetHorizontalDistance(center, &gGroundView.cam.pos);
            return 1;
        }
    }
    return 0;
}

// Halves the ground node's grid size for fan geometry, batching and object detail tests.
inline s16 GetGroundNodeHalfSize(const GroundNode* n) { return n->size / 2; }

// Tests mask 0x800000 to skip the node's ground object lookup while keeping its terrain fan.
inline u32 FanCellSkipsGroundObjects(const FanCell* c) { return (c->bits >> 23) & 1; }

// Extracts the three-bit material index at shift 6 for both the placement grid and each point's object slot.
inline u32 GetFanCellMaterialIndex(const FanCell* c) { return (c->bits >> 6) & 7; }

// Scales grid coordinates into world X and Z and takes Y from the heightfield. Every caller passes no normal.
inline void GroundCellToWorld(ValVec3* out, ValVec3* a, s16 x, s16 y) {
    out->x = x * gGroundCellSize;
    out->z = y * gGroundCellSize;
    out->y = GetHeightfieldHeight(a, out->x, out->z);
}

// Adds a fan vertex if space remains and returns the last index, or zero if the ground material is absent.
inline u16 AddGroundVertex(const ValVec3* p) { return AddGMatVertex(gGroundMaterial, p); }

// Starts a ground batch with a placeholder for the count followed by the first vertex index.
inline void InitGroundBatch(GBatch* b, u16 vertex_index) {
    b->used = 0;
    b->Add(0);
    b->Add(vertex_index);
}

// DrawNode scales grid coordinates by cell size and requests height without a normal.
// The tiled height includes weighted morph layers. AddGMatVertex supplies the index.
inline u16 AddGroundVertexAt(s16 x, s16 y) {
    ValVec3 p;
    p.x = x * gGroundCellSize;
    p.z = y * gGroundCellSize;
    p.y = GetHeightfieldHeight(0, p.x, p.z);
    return AddGMatVertex(gGroundMaterial, &p);
}

// Appends a perimeter or closing vertex index to the ground fan if the batch has room.
inline void AddGroundIndex(GBatch* b, u16 vertex_index) { b->Add(vertex_index); }

// Writes the fan count in slot zero of 24, counting the center and any closing index that fits.
inline void StoreGroundBatchCount(GBatch* b) { b->idx[0] = b->used - 1; }

// Returns a placement point. Its material slot selects the object and its quadrant and weights locate it.
inline SkagPoint* GetSkagPoint(SkagBag* l, int item_index) { return &l->data[item_index]; }

// Counts all points in the bag. From the used count onward, queued objects take the ground node's fade.
inline int GetSkagPointCount(SkagBag* l) { return l->count; }

// Returns the edge buffer for this size after filling four rows of n + 1 indices with 0xFFFF.
inline u16* GetGroundEdgeBuffer(int n) {
    u16* p = gGroundWeightTable + gGroundEdgeOffsets[SizeLevel(n)];
    memset(p, -1, (n + 1) * 8);
    return p;
}

// Pushes a stack entry with only size set. SplitNode uses a negative size for a marker skipped on pop.
inline void PushGroundNodeSize(GroundStack* s, s16 size) {
    GroundNode* n = &s->nodes[s->count++];
    n->size = size;
}

// SplitNode pushes one child onto the ground stack here.
// The last two edge arguments arrive in order 3, 2 and go into their numbered slots.
inline void PushGroundNode(GroundStack* s, s16 x, s16 y, s16 size, int morph_corner, f32 blend, u16* e0, u16* e1,
                           u16* e3, u16* e2) {
    GroundNode* n = &s->nodes[s->count++];
    n->x = x;
    n->y = y;
    n->size = size;
    n->morph_corner = morph_corner;
    n->blend = blend;
    n->edge[0] = e0;
    n->edge[1] = e1;
    n->edge[2] = e2;
    n->edge[3] = e3;
}

// Builds the triangle fan of one visible node and places its scattered objects.
static inline void DrawNode(GroundNode* n, FanCell* cell) {
    GBatch buf;
    if (!BeginGroundBatch(gGroundMaterial, &buf, cell, GetGroundNodeHalfSize(n))) {
        return;
    }
    // Corner offsets of each side, in half-node steps: start, middle and end.
    s16 startX[4] = {1, -1, -1, 1};
    s16 startY[4] = {1, 1, -1, -1};
    s16 midX[4] = {0, -1, 0, 1};
    s16 midY[4] = {1, 0, -1, 0};
    s16 endX[4] = {-1, -1, 1, 1};
    s16 endY[4] = {1, -1, -1, 1};
    s16 step = GetGroundNodeHalfSize(n);
    if (GetGroundNodeHalfSize(n) >= 4) {
        SetFanCellTreeFade(cell, GetGroundNodeHalfSize(n), n->blend);
    }
    s32 used = 0;
    SkagBag* bag = 0;
    int i;
    if (!FanCellSkipsGroundObjects(cell)) {
        s16 bx = n->x - step;
                s16 by = n->y - step;
                bag = GetSkagBag(&used, bx, by, step * 2, GetFanCellMaterialIndex(cell));
    }
    f32 alpha = LerpRange(0.0f, 0.6f, 0.0f, 1.0f, n->blend);
    ValV3 corner[5];
    RVec3* centerp = bag ? &corner[4] : 0;

    RVec3 here;
    GroundCellToWorld(&here, 0, n->x, n->y);
    if (centerp) {
        *centerp = here;
    }
    u16 id;
    u16* e;
    // Blend the fan center from the morph corner while keeping the original center for object placement
    if (1.0f != alpha) {
        RVec3 from;
        e = n->edge[n->morph_corner];
        u16 at = n->morph_corner < 2 ? 0 : n->size;
        if (e[at] > 0xFFFD) {
            s16 px[4] = {-1, 1, 1, -1};
            s16 py[4] = {-1, -1, 1, 1};
            s16 fx = n->x + px[n->morph_corner] * GetGroundNodeHalfSize(n);
                s16 fy = n->y + py[n->morph_corner] * GetGroundNodeHalfSize(n);
                GroundCellToWorld(&from, 0, fx, fy);
        } else {
            GetGMatVertex(gGroundMaterial, &from, e[at]);
        }
        ValVec3 mixed;
        LerpVec3(&mixed, &from, &here, alpha);
        id = AddGroundVertex(&mixed);
    } else {
        id = AddGroundVertex(&here);
    }
    InitGroundBatch(&buf, id);

    // Reuse the preceding and following edges' corner indices before allocating missing vertices
    u16 prev = n->edge[3][0];
    for (i = 0; i < 4; i++) {
        e = n->edge[i];
        u16* first = i < 2 ? e : e + n->size;
        u16* last = i >= 2 ? e : e + n->size;
        u16* edge_mid = e + n->size / 2;
        if (*first == 0xFFFF) {
            if (prev < 0xFFFD) {
                *first = prev;
            } else {
                *first = AddGroundVertexAt(n->x + step * startX[i], n->y + step * startY[i]);
            }
        }
        if (bag) {
            if (*first == 0xFFFE) {
                bag = 0;
            } else {
                GetGMatVertex(gGroundMaterial, &corner[i], *first);
                corner[i].x = gGroundCellSize * (f32)(n->x + step * startX[i]);
                corner[i].z = gGroundCellSize * (f32)(n->y + step * startY[i]);
                SubtractVec3(&corner[i], corner[i], corner[4]);
            }
        }
        if (*edge_mid == 0xFFFF) {
            s16 mx = n->x + step * midX[i];
            s16 my = n->y + step * midY[i];
            if (1.0f == alpha) {
                *edge_mid = AddGroundVertexAt(mx, my);
            } else {
                RVec3 a;
                if (*first > 0xFFFD) {
                    GetGMatVertex(gGroundMaterial, &a, *first);
                } else {
                    GroundCellToWorld(&a, 0, n->x + step * startX[i], n->y + step * startY[i]);
                }
                RVec3 b;
                GroundCellToWorld(&b, 0, mx, my);
                ValVec3 m;
                LerpVec3(&m, &a, &b, alpha);
                *edge_mid = AddGroundVertex(&m);
            }
        }
        if (*last == 0xFFFF) {
            u16 v = 0;
            switch (i) {
            case 0:
                v = n->edge[1][0];
                break;
            case 1:
                v = n->edge[2][n->size];
                break;
            case 2:
                v = n->edge[3][n->size];
                break;
            case 3:
                v = n->edge[0][0];
                break;
            }
            if (v < 0xFFFD) {
                *last = v;
            } else {
                *last = AddGroundVertexAt(n->x + step * endX[i], n->y + step * endY[i]);
            }
        }
        // Walk the last two edges backward so all four sides wind around the fan in order
        if (i < 2) {
            for (int j = 0; j < n->size; j++) {
                if (*e == 0xFFFF) {
                    *e = 0xFFFE;
                } else if (*e != 0xFFFE) {
                    AddGroundIndex(&buf, *e);
                }
                e++;
            }
        } else {
            int j = n->size;
            for (e += j; j > 0; j--) {
                if (*e == 0xFFFF) {
                    *e = 0xFFFE;
                } else if (*e != 0xFFFE) {
                    AddGroundIndex(&buf, *e);
                }
                e--;
            }
        }
        prev = *last;
    }
    AddGroundIndex(&buf, prev);
    StoreGroundBatchCount(&buf);
    EndGroundBatch(gGroundMaterial, cell, &buf, GetGroundNodeHalfSize(n), alpha);

    // Place objects from the center and two adjacent corners, fading only entries from index used onward
    if (bag && (GetGroundNodeHalfSize(n) < 8 || (GetGroundNodeHalfSize(n) == 8 && n->blend > 0.5f))) {
        int material_index = GetFanCellMaterialIndex(cell);
        for (int j = 0; j < GetSkagPointCount(bag); j++) {
            SkagPoint* ground_item = GetSkagPoint(bag, j);
            if (ground_item->slots[material_index]) {
                RVec3 pos;
                AddScaledVec3(&pos, corner[4], corner[ground_item->quad], ground_item->x);
                AddScaledVec3(&pos, pos, corner[(ground_item->quad + 1) & 3], ground_item->y);
                if (j < used) {
                    QueueObjLoc(ground_item->slots[material_index], &pos, ground_item->id, 1.0f);
                } else {
                    QueueObjLoc(ground_item->slots[material_index], &pos, ground_item->id, alpha);
                }
            }
        }
    }
}

// Allocates gGroundWeightTable, the quadtree walk's edge vertex ids: for each node size 2, 4, ... up to n, a block of
// four rows of size + 1 ids, its start kept in gGroundEdgeOffsets. InitGroundVis calls it with 0x400.
void AllocGroundWeightTable(int n) {
    int lvl = 1;
    int ofs = 0;
    for (int s = 2; s <= n; s *= 2) {
        gGroundEdgeOffsets[lvl] = ofs;
        ofs += (s + 1) * 4;
        lvl++;
    }
    gGroundWeightTable = new ("wtab") u16[ofs];
}

// Frees the ground edge index table at shutdown and clears its global pointer.
void FreeGroundWtab(void) { FreeU16Array(&gGroundWeightTable); }

// Deletes the array if *p is non-null and clears the caller's slot.
void FreeU16Array(u16** p) {
    if (*p) {
        delete[] *p;
        *p = 0;
    }
}

// BuildVisibleGround sets the view quadrant from the X and Z components of the camera's Z axis.
void SetGroundCameraQuadrant(const ValMatrix* cam) {
    f32 x = cam->rot.z.x;
    if (x * cam->rot.z.z > 0.0f) {
        gGroundViewQuadrant = x > 0.0f ? 3 : 0;
        return;
    }
    gGroundViewQuadrant = x > 0.0f ? 1 : 2;
}

// Returns the straight-line distance between the two points in the XZ plane.
f32 GetHorizontalDistance(const ValVec3* a, const ValVec3* b) {
    return sqrt(Sq(a->x - b->x) + Sq(a->z - b->z));
}

// Draws the race ground markings, the track object effects and the static objects, one-sided ones last; DrawGround
// calls it after the terrain layers.
void DrawGroundObjects(void) {
    BeginModelQueue();
    PushCameraDepthScale(1.1f);
    DrawRaceGroundMarkings(0);
    RestoreCameraProjection();
    DrawTrackObjectEffects(0);
    DrawStaticObList();
    DrawAllTexPriorities();
    ResetTevAlpha();
    DrawOneSidedStaticObjects();
}

// Rebuilds XL objects for PrepareGroundSceneResources, adding racing lines only when HasSwlmap is false.
void LoadXLObjects(void) {
    ClearXLObjects();
    if (!HasSwlmap()) {
        XLAddRacingLines();
    }
    LoadAllPreloaders();
    XLEndAddObjects();
}

// Checks that the ground edge table exists before placer and tree draws and road and surface queries.
int HasGroundWeightTable(void) { return gGroundWeightTable != 0; }

// Sets the render ambient color to 0x555766 and the light color to 0xFFF5D9.
void SetGroundLightColors(void) {
    SetRenderAmbientColor(0x555766);
    SetRenderLightColor(0xFFF5D9);
}

// Sets up the ground when there is no graf resource (LoadGrafResource calls it): tables, materials, objects, trees,
// boats, water (without "swlmap.tex") and the LOD distances.
void InitGroundVis(void) {
    gHasSwellMap = ResourceExists("swlmap.tex");
    AllocGroundWeightTable(0x400);
    InitFanGround();
    LoadSkagBags();
    InitGmat();
    LoadSwlMapTexture();
    InitGroundObjects();
    LoadUmat();
    LoadLayerWeightMaps();
    LoadRoadOpacityTexture();
    InitXLObjects();
    InitTrees();
    LoadBoatData();
    if (!gHasSwellMap) {
        InitWater();
    }
    LoadUMats();
    waterLayer = GetUMatGlobalParams()->GetInt("water_layer", -1);
    crystalMode = GetUMatGlobalParams()->GetBool("crystal_mode", 0);
    f32 dist[8];
    dist[0] = 10.0f * (2.0f * gGroundCellSize);
    dist[1] = 4.0f * (4.0f * gGroundCellSize);
    dist[2] = 4.0f * (8.0f * gGroundCellSize);
    dist[3] = 10.0f * (16.0f * gGroundCellSize);
    dist[4] = 4.0f * (32.0f * gGroundCellSize);
    dist[5] = 3.0f * (64.0f * gGroundCellSize);
    dist[6] = 2.0f * (128.0f * gGroundCellSize);
    dist[7] = 256.0f * gGroundCellSize;
    f32 sum = dist[0];
    int childSize = 2;
    f32* out = &gGroundLodDistances[1];
    f32* next = &dist[1];
    for (int i = 0; i < 7; i++) {
        f32 spacing = *next;
        // Minimum gap is the sum of the half-diagonals of a child and its parent.
        f32 minGap = (1.4142f * (0.5f * gGroundCellSize)) * (childSize + 2 * childSize);
        *out = sum;
        sum += MaxF(minGap, spacing);
        childSize *= 2;
        out++;
        next++;
    }
    FillDefaultFanCells();
    gWaterLayerThreshold = 0xFA;
}

// Frees the ground: sky, water (when there is no swlmap), boats, trees, objects, umats, materials and the ground
// tables; resets waterLayer to -1 and gActiveGroundSet.
void ShutdownGroundVis(void) {
    waterLayer = -1;
    SkyUnload();
    if (!HasSwlmap()) {
        FreeWaterSystems();
    }
    UnloadBoatModels();
    FreeTrees();
    ShutdownXLObjects();
    ResetPreloaders();
    FreeUMats();
    FreeRoadOpacity();
    FreeObjectPlacerSets();
    FreeSwlMap();
    FreeGroundMaterials();
    FreeSkagBags();
    ReleaseLayerWeightTextures();
    EndFanGround();
    FreeGroundWtab();
    gActiveGroundSet = 0;
}

// Without a graf resource, PrepareTrackRenderResources initializes the sky,
// sets fan visibility masks and loads XL objects.
void PrepareGroundSceneResources(void) {
    InitSky();
    {
        ScopeTimer t("FanInfoSetVisibilityMasks");
        FanInfoSetVisibilityMasks();
    }
    LoadXLObjects();
}

// Loads the tree list and initializes tree obstacles on the ground path used when track.grf is absent.
void LoadGroundTrees(void) { LoadTrees(); }


// Puts the active ground set (GetUMat(0) when none is set) into use: its material, set placer, road texture names and
// sky; BuildVisibleGround calls it first.
void ApplyActiveGroundSet(void) {
    if (!gActiveGroundSet) {
        SetCurrentGroundSet(GetUMat(0));
    }
    gGroundMaterial = gActiveGroundSet->material;
    gGroundSetPlacer = gActiveGroundSet->set_placer;
    for (int i = 0; i < 4; i++) {
        SetDecalTextureName(gActiveGroundSet->road[i].name, i);
    }
    SetSkyOrDefault(gActiveGroundSet->sky);
}

// Push a node's four children.
static inline void SplitNode(const GroundNode& cur, f32 blend) {
    u16* m3;
    u16* m2;
    u16* m1;
    u16* p;
    s32 childHalf = cur.size / 2;
    s16 q = childHalf;
    int o = childHalf / 2;
    p = GetGroundEdgeBuffer(q);
    int s = q + 1;
    m1 = p + s;
    m2 = p + s * 2;
    m3 = p + s * 3;
    PushGroundNodeSize(&gGroundNodeStack, -q);
    // Children are pushed nearest first for the view quadrant, so the farthest comes off the stack first.
    switch (gGroundViewQuadrant) {
    case 3:
        PushGroundNode(&gGroundNodeStack, cur.x - o, cur.y - o, q, 2, blend, m3, cur.edge[1] + q, m1, cur.edge[2] + q);
        PushGroundNode(&gGroundNodeStack, cur.x + o, cur.y - o, q, 3, blend, m2, m1, cur.edge[3] + q, cur.edge[2]);
        PushGroundNode(&gGroundNodeStack, cur.x - o, cur.y + o, q, 1, blend, cur.edge[0] + q, cur.edge[1], p, m3);
        PushGroundNode(&gGroundNodeStack, cur.x + o, cur.y + o, q, 0, blend, cur.edge[0], p, cur.edge[3], m2);
        break;
    case 2:
        PushGroundNode(&gGroundNodeStack, cur.x + o, cur.y - o, q, 3, blend, m2, m1, cur.edge[3] + q, cur.edge[2]);
        PushGroundNode(&gGroundNodeStack, cur.x + o, cur.y + o, q, 0, blend, cur.edge[0], p, cur.edge[3], m2);
        PushGroundNode(&gGroundNodeStack, cur.x - o, cur.y - o, q, 2, blend, m3, cur.edge[1] + q, m1, cur.edge[2] + q);
        PushGroundNode(&gGroundNodeStack, cur.x - o, cur.y + o, q, 1, blend, cur.edge[0] + q, cur.edge[1], p, m3);
        break;
    case 1:
        PushGroundNode(&gGroundNodeStack, cur.x - o, cur.y + o, q, 1, blend, cur.edge[0] + q, cur.edge[1], p, m3);
        PushGroundNode(&gGroundNodeStack, cur.x + o, cur.y + o, q, 0, blend, cur.edge[0], p, cur.edge[3], m2);
        PushGroundNode(&gGroundNodeStack, cur.x - o, cur.y - o, q, 2, blend, m3, cur.edge[1] + q, m1, cur.edge[2] + q);
        PushGroundNode(&gGroundNodeStack, cur.x + o, cur.y - o, q, 3, blend, m2, m1, cur.edge[3] + q, cur.edge[2]);
        break;
    case 0:
        PushGroundNode(&gGroundNodeStack, cur.x + o, cur.y + o, q, 0, blend, cur.edge[0], p, cur.edge[3], m2);
        PushGroundNode(&gGroundNodeStack, cur.x + o, cur.y - o, q, 3, blend, m2, m1, cur.edge[3] + q, cur.edge[2]);
        PushGroundNode(&gGroundNodeStack, cur.x - o, cur.y + o, q, 1, blend, cur.edge[0] + q, cur.edge[1], p, m3);
        PushGroundNode(&gGroundNodeStack, cur.x - o, cur.y - o, q, 2, blend, m3, cur.edge[1] + q, m1, cur.edge[2] + q);
        break;
    }
}
// Converts a quadtree cell half-size in grid units to world units.
static inline f32 GroundCellRadius(int half) {
    f32 radius = gGroundCellSize * half;
    return radius;
}

// Computes a quadtree node's world center and k, the factor on its radius in the view tests (NodeVisible).
static inline f32 GroundNodeCenterBound(GroundNode* n, FanCell* cell, int half, ValVec3& center) {
    f32 k;
    if (half > 64) {
        center.x = n->x * gGroundCellSize;
        center.z = n->y * gGroundCellSize;
        center.y = GetHeightfieldHeight(0, center.x, center.z);
        k = 2.1213f;
    } else {
        center.x = n->x * gGroundCellSize;
        int h = n->size / 2;
        center.z = n->y * gGroundCellSize;
        center.y = -12.0f + (f32)((cell->bits >> 14) & 0x1FF);
        k = Mul((f32)(((cell->bits >> 10) & 0xF) + 1), 1.5f);
        if (h < 4) {
            k *= (f32)(4 / h);
        }
    }
    return k;
}

// Walks the terrain quadtree from the camera, building the visible cell batches and their scattered objects: a
// visible node far enough away for its level is drawn, the others are split, blending toward the finer level. First
// applies the active ground set and biases distances by the camera's height above the ground.
void BuildVisibleGround(const ValMatrix* cam) {
    ApplyActiveGroundSet();
    ResetGMatGeometry(gGroundMaterial);
    ResetSetPlacer(gGroundSetPlacer);
    gGroundView.cam = *cam;
    SetGroundCameraQuadrant(&gGroundView.cam);

    f32 above = -10.0f + gGroundView.cam.pos.y - GetGroundHeightNoHint(gGroundView.cam.pos.x, gGroundView.cam.pos.z);
    gGroundDistanceBias = GetTerrainPickDistanceBias() + (MaxF(0.0f, above));

    // Keep both the tangent and reciprocal cosine of each half angle for the ground visibility tests.
    f32 aspect = GetViewportAspect();
    f32 fov = GetEffectiveFov();
    f32 fovY = 2.0f * (f32)atan((f32)tan(fov / 2.0f) / aspect);
    gGroundView.coneSide.tanHalf = tan(fov / 2.0f);
    f32 cosSide = (f32)sin(M_PI / 2.0f - fov / 2.0f);
    gGroundView.coneSide.secHalf = 1.0f / cosSide;
    gGroundView.coneUp.tanHalf = tan(fovY / 2.0f);
    f32 cosUp = (f32)sin(M_PI / 2.0f - fovY / 2.0f);
    gGroundView.coneUp.secHalf = 1.0f / cosUp;
    f32 tmp;
    GetProjectionParams(&tmp, &gGroundView.znear, &gGroundView.zfar, &tmp);

    // Seed the quadtree stack with the full 1024x1024 root node and mark its edge vertex ids unset (0xFFFF).
    u16* root = gGroundWeightTable + gGroundEdgeOffsets[SizeLevel(0x400)];
    memset(root, -1, (0x400 + 1) * 8);
    PushGroundNode(&gGroundNodeStack, 0, 0, 0x400, 0, 1.0f, root, root + 0x401, root + 0x802, root + 0xC03);

    // Walk the quadtree on a stack. Skip hidden nodes and split only when a finer level is needed.
    FanCell* cell = 0;
    while (gGroundNodeStack.count != 0) {
        GroundNode* n = &gGroundNodeStack.Pop();
        if (n->size < 0) {
            continue;
        }
        int half = n->size / 2;
        if (half >= 4 && half <= 64) {
            cell = GetFanCell(n->x, n->y, half);
        }
        f32 dist = 0.0f;
        half = n->size / 2;
        f32 radius = GroundCellRadius(half);
        ValVec3 center;
        f32 blend;
        f32 k = GroundNodeCenterBound(n, cell, half, center);
        if (!NodeVisible(&center, radius, k, &dist)) {
            continue;
        }

        blend = -1.0f;
        int draw;
        if (n->size > 128) {
            blend = 1.0f;
            draw = 0;
        } else {
            f32 e = gGroundDistanceBias + (dist - 1.4142f * (n->size * gGroundCellSize / 2.0f));
            if (0.0f > e) {
                e = 0.0f;
            }
            int lvl = SizeLevel(n->size);
            draw = e >= gGroundLodDistances[lvl - 1];
            if (!draw) {
                f32 f = InvLerp(gGroundLodDistances[lvl - 1], gGroundLodDistances[lvl - 2], e);
                f = Clamp(f, 0.0f, 1.0f);
                blend = Lerp(0.0f, 1.0f, f);
            }
        }

        if (draw) {
            DrawNode(n, cell);
        } else {
            int h = n->size / 2;
            if (h == 4) {
                SetFanCellTreeFade(cell, h, n->blend);
            }
            GroundNode cur;
            cur = *n;
            SplitNode(cur, blend);
        }
    }
}

// Builds visible terrain using the camera of the view currently being drawn.
void BuildGroundForCurrentView(void) { BuildVisibleGround(GetViewCamera(-1)); }

// Draws the car screen's ground layers, trees and placed objects, then clears
// the owner filter before ending the ground pass.
void DrawUIGround(void) {
    BeginGroundDraw();
    DrawGMatLayers(gGroundMaterial);
    DrawTrees();
    DrawSetPlacer(gGroundSetPlacer);
    ClearSkagOwnerFilter();
    EndGroundDraw();
}

// Draws the ground without a graf resource (DrawTrackGraf calls it): the terrain layers, culled the other way in mirror
// mode, then DrawGroundObjects, the terrain chunks and the shadow volume pass, and sets the ground light colours.
void DrawGround(void) {
    BeginGroundDraw();
    RaceOpts* race_opts = GetWorldRaceOpts();
    int mode = 1;
    if ((race_opts->flags >> 1) & 1) {
        mode = 2;
    }
    int old = SwapCullMode(mode);
    DrawGMatLayers(gGroundMaterial);
    SwapCullMode(old);
    EndGroundDraw();
    DrawGroundObjects();
    DrawTerChunks();
    DrawShadowVolumePass(0);
    SetGroundLightColors();
}

// DrawWorldView draws the ground set placer in its own pass only when a ground weight table exists.
void DrawGroundPlacers(void) {
    if (HasGroundWeightTable()) {
        BeginGroundDraw();
        DrawSetPlacer(gGroundSetPlacer);
        ClearSkagOwnerFilter();
        EndGroundDraw();
    }
}

// DrawWorldView updates and draws trees here only if the ground weight table exists.
void DrawWorldTrees(void) {
    if (HasGroundWeightTable()) {
        BeginGroundDraw();
        UpdateAndDrawTrees();
        EndGroundDraw();
    }
}

// Resolves the new set's skag grids only when the pointer changes, then stores it as the active ground set.
void SetCurrentGroundSet(UMat* g) {
    if (gActiveGroundSet != g) {
        ResolveSkagGrids(g->set_placer);
    }
    gActiveGroundSet = g;
}

// Tests whether x and z are strictly inside the square extending 512 ground cells each way from the origin.
static inline int InWorld(const ValVec3* p) {
    f32 half = 1024.0f * gGroundCellSize / 2.0f;
    return p->x > -half && p->x < half && p->z > -half && p->z < half;
}

// World position to grid cell.
static inline int Grid(f32 v) { return v / gGroundCellSize; }
// Gives the 8 by 8 fan cell holding p's grid X and Z (size 4 is its half width), looked up by that cell's center.
static inline FanCell* CellAt(const ValVec3* p) {
    int x = Grid(p->x);
    int z = Grid(p->z);
    return GetFanCell((s16)(x & ~7) + 4, (s16)(z & ~7) + 4, 4);
}

// Car physics and the stuck check treat points outside the map as
// off road only when the ground weight table exists.
int IsPositionOffRoad(const ValVec3* p) {
    if (HasGroundWeightTable()) {
        if (InWorld(p)) {
            return !(CellAt(p)->bits & kFanCellOnRoad);
        }
        return 1;
    }
    return 0;
}

// The surface type of the ground layer under p, its onroad or offroad_surface_type by the cell's road bit; 0 with no
// weight table or active ground set, off the grid, or for a layer the material lacks. carbody keeps it in groundH.
int GetGroundSurfaceType(const ValVec3* p) {
    int r = 0;
    if (HasGroundWeightTable() && gActiveGroundSet) {
        if (InWorld(p)) {
            u32 f = CellAt(p)->bits;
            r = GetGMatLayerSurface(gActiveGroundSet->material, (f >> 6) & 7, ((f >> 24) & 1) ^ 1);
        }
    }
    return r;
}

// Whether p is over water: in crystal_mode, ground lower than -0.95 there; else the water_layer weight above
// gWaterLayerThreshold, a point off the grid counting as water; 0 when there is no water_layer.
int IsOverWater(const ValVec3& p) {
    if (crystalMode) {
        return GetGroundHeightNoHint(p.x, p.z) < -0.95f;
    }
    if (waterLayer >= 0) {
        if (InWorld(&p)) {
            int x = p.x / gGroundCellSize;
            int z = p.z / gGroundCellSize;
            return GetLayerWeight(x, z, waterLayer) > (u8)gWaterLayerThreshold;
        }
        return 1;
    }
    return 0;
}

// Runs the ground sky pass for US tracks, including lightning and the sun flare direction update.
void DrawGroundSky(void) { SkyDraw(); }

// Unused editor getter for the layer protected from painting (-1 if none). IsOverWater reads the field directly.
s32 GetWaterLayer(void) { return waterLayer; }

// Reports whether swlmap.tex was found at ground setup. US tracks lack it, so this returns false.
int HasSwlmap(void) { return gHasSwellMap; }

// Returns the cached crystal flag for ground merging and rendering. Only hugh_test.trk sets it in umat.val.
int IsCrystalMode(void) { return crystalMode; }
