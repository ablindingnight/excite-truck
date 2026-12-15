// Ground visibility (0x802AE5E0-0x802B0628): sets up and tears down the terrain subsystems,
// keeps the active ground set, and walks the terrain quadtree to build per-frame visibility masks.
// Names are guesses apart from the value keys and messages.
// Talks to: gmat, xlobj, objplace, tree, faninfo, mrender.
#include <revolution/MTX/vec.h>
#include <string.h>
#include "game/common.h"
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
#include "game/groundvis.h"
#include "game/raceopts.h"
#include <revolution/MTX.h>
#include "game/vec3_init.h"
#include <math.h>
// Cell size in world units: retail's first .sdata2 entry. A whole number, so MWCC keeps the load.
const f32 gGroundCellSize = 2;


// A quadtree node waiting to be visited.
struct GroundNode {
    s16 x;      // offset 0x0
    s16 y;      // offset 0x2
    s16 size;   // offset 0x4
    s16 morph_corner;   // offset 0x6
    f32 scale;     // offset 0x8
    u16* edge[4];  // offset 0xC: vertex ids along each side (0xFFFF = not computed, 0xFFFE = skipped)
};

struct GroundStack {
    s32 count;             // offset 0x0
    GroundNode nodes[64];  // offset 0x4
    // PROVISIONAL: actual stack-element operation; original name unproven.
    GroundNode& Pop(void) { return nodes[--count]; }
};

struct GroundLayer {
    u32 a;  // offset 0x0
    u32 b;  // offset 0x4
};

struct GroundSet {
    u8 pad0[0x4];
    GMat* terrain;           // offset 0x4
    u32 objects;           // offset 0x8
    GroundLayer layers[4];  // offset 0xC
    u32 sky;               // offset 0x2C
};

struct GroundList {
    void* items;  // offset 0x0
    u32 count;    // offset 0x4
};

// An object scattered over a cell, placed between the cell centre and one of its corners.
struct GroundItem {
    f32 t0;           // offset 0x0
    f32 t1;           // offset 0x4
    u16 kind;         // offset 0x8
    u16 corner;       // offset 0xA
    void* lists[6];   // offset 0xC, one object list per terrain material layer
};

struct GroundBuf {
    u16* data;  // offset 0x0
    u16 count;  // offset 0x4
    u16 cap;    // offset 0x6
    void Add(u16 v) {
        if (count < cap) {
            data[count++] = v;
        }
    }
};


#include "game/scopetimer.h"
#include "game/mathutil.h"

extern "C" {
f32 GetHeightfieldHeight(int a, f32 x, f32 z);
PlainValMatrix* GetViewCamera(s32 a);
void DrawStaticObList(void);
void DrawOneSidedStaticObjects(void);
void DrawTerChunks(void);
void DrawTrackObjectEffects(int a);
void DrawRaceGroundMarkings(int a);
void DrawShadowVolumePass(int a);
void InitGmat(void);
void FreeGroundMaterials(void);
#ifdef __MWERKS__
u32 AddGMatVertex(GMat* t, const ValVec3* p);  // defined u16 in gmat.cpp; MWCC callees extend r3, retail callers read it whole
#else
u16 AddGMatVertex(GMat* t, const ValVec3* p);  /* PORT: the definition's width (x86 leaves the upper bits undefined) */
#endif
void DrawGMatLayers(GMat* t);
void InitGroundObjects(void);
void FreeObjectPlacerSets(void);
void DrawSetPlacer(u32 o);
void LoadSkagBags(void);
void FreeSkagBags(void);
void ClearSkagOwnerFilter(void);
void ResolveSkagGrids(u32 o);
void LoadUmat(void);
void FreeUMats(void);
void LoadUMats(void);
GroundSet* GetUMat(int a);
void InitXLObjects(void);
void ShutdownXLObjects(void);
void ClearXLObjects(void);
void XLAddRacingLines(void);
void XLEndAddObjects(void);
void SetDecalTextureName(u32 a, int i);
void LoadLayerWeightMaps(void);
void ReleaseLayerWeightTextures(void);
u32 GetLayerWeight(short x, short z, int layer);  // layer weight (lweight.cpp; defined there returning u8)
void InitTrees(void);
void LoadTrees(void);
void FreeTrees(void);
void DrawTrees(void);
void UpdateAndDrawTrees(void);
void InitFanGround(void);
void EndFanGround(void);
void FillDefaultFanCells(void);
void FanInfoSetVisibilityMasks(void);
void InitWater(void);
void FreeWaterSystems(void);
void InitSky(void);
void SkyUnload(void);
void SkyDraw(void);
void SetSkyOrDefault(u32 a);
void LoadRoadOpacityTexture(void);
void FreeRoadOpacity(void);
void LoadBoatData(void);
void UnloadBoatModels(void);
void LoadSwlMapTexture(void);
void FreeSwlMap(void);
void LoadAllPreloaders(void);
void ResetPreloaders(void);
}

void* operator new[](size_t size, const char* name);


GroundSet* gActiveGroundSet;   // active ground set
GMat* gGroundMaterial;          // terrain
u32 gGroundSetPlacer;          // objects
s32 gWaterLayerThreshold;
u8 gHasSwellMap;           // has a swell map
u8 crystalMode;           // crystal mode
s32 waterLayer = -1;     // water layer
u16* gGroundWeightTable;         // visibility masks
s32 gGroundViewQuadrant;          // view quadrant
f32 gGroundDistanceBias;

static GroundStack gGroundNodeStack;
static s32 gGroundMaskOffsets[40];  // per-level mask offsets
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
    PlainValMatrix cam;  // offset 0x0
    ViewCone coneV;   // offset 0x30
    ViewCone coneH;   // offset 0x38
    f32 znear;        // offset 0x40
    f32 zfar;         // offset 0x44
};

static f32 gGroundLodDistances[8];      // LOD switch distances
static GroundView gGroundView;

extern "C" {

void FreeU16Array(u16** p);

// The inline quadtree helpers (MaskLevel .. DrawNode) are defined HERE, before the first function: retail keeps the
// eight s16 corner tables of DrawNode right after the cell size in .sdata2, i.e. the helper was parsed before the
// early functions created their literals. Prototypes for what the helpers call follow.
void AllocGroundWeightTable(int n);
void FreeU16Array(u16** p);
void SetGroundCameraQuadrant(const PlainValMatrix* cam);
f32 GetHorizontalDistance(const Vec* a, const Vec* b);
void DrawGroundObjects(void);
void LoadXLObjects(void);
void SetGroundLightColors(void);
void InitGroundVis(void);
void ShutdownGroundVis(void);
void PrepareGroundSceneResources(void);
void ApplyActiveGroundSet(void);

// Mask level for a node of size n: log2(n) for powers of two, from the float exponent.
static inline int MaskLevel(int n) {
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

void PushGroundNode(GroundStack* s, s16 x, s16 y, s16 size, int unk6, f32 scale, u16* e0, u16* e1, u16* e3, u16* e2);
void PushGroundNodeSize(GroundStack* s, s16 size);
u16* GetGroundEdgeBuffer(int n);
int GetGroundListCount(GroundList* l);
void* GetGroundListItem(GroundList* l, int item_index);
void StoreGroundBufCount(GroundBuf* b);
void AddGroundIndex(GroundBuf* b, u16 vertex_index);
u16 AddGroundVertexAt(s16 x, s16 y);
void InitGroundBuf(GroundBuf* b, u16 vertex_index);
u16 AddGroundVertex(const ValVec3* p);
void GroundCellToWorld(ValVec3* out, int a, s16 x, s16 y);
void fn_802B0114(ValVec3* v);
u32 GetFanCellMaterialIndex(const FanCell* c);
u32 fn_802B0124(const FanCell* c);
s16 GetGroundNodeHalfSize(const GroundNode* n);

f32 fn_80203FF0(void);
f32 GetViewportAspect(void);
f32 GetEffectiveFov(void);
void ResetGMatGeometry(GMat* t);
void ResetSetPlacer(u32 o);
int BeginGroundBatch(GMat* t, GroundBuf* out, FanCell* cell, s16 half);
void EndGroundBatch(GMat* t, FanCell* cell, GroundBuf* batch, s16 half, f32 alpha);
void GetGMatVertex(GMat* t, ValVec3* out, int vertex_index);
void SetFanCellTreeFade(FanCell* cell, s16 lod, f32 blend);
GroundList* GetSkagBag(s32* used, s16 x, s16 y, s16 size, int lod);
void CopyVec3(ValVec3* dst, const ValVec3* src);
void LerpVec3(ValVec3* out, const ValVec3* a, const ValVec3* b, f32 t);
void SubtractVec3(ValVec3* out, const ValVec3* a, const ValVec3* b);
void AddScaledVec3(ValVec3* out, const ValVec3* a, const ValVec3* b, f32 t);
void QueueObjLoc(void* list, const ValVec3* pos, u16 kind, f32 scale);
}

f32 Remap(f32 lo, f32 hi, f32 outLo, f32 outHi, f32 v);

extern "C" {




static inline int NodeVisible(const Vec* center, f32 radius, f32 k, f32* dist) {
    // Cone margins as locals, horizontal first: retail creates 40.0f before 18.0f although the vertical test comes first.
    f32 padH = 40.0f;
    f32 padV = 18.0f;
    Vec d;
    d.x = center->x - gGroundView.cam.origin.x;
    d.y = center->y - gGroundView.cam.origin.y;
    d.z = center->z - gGroundView.cam.origin.z;
    f32 depth = PSVECDotProduct(&d, &gGroundView.cam.basis.z);
    f32 r = radius * k;
    if (depth + r < gGroundView.znear || depth - r > gGroundView.zfar) {
        return 0;
    }
    f32 ax = AbsD(PSVECDotProduct(&d, &gGroundView.cam.basis.x));
    if (gGroundView.coneV.Holds(ax, depth, padV, radius, k)) {
        f32 ay = AbsD(PSVECDotProduct(&d, &gGroundView.cam.basis.y));
        if (gGroundView.coneH.Holds(ay, depth, padH, radius, k)) {
            *dist = GetHorizontalDistance(center, &gGroundView.cam.origin);
            return 1;
        }
    }
    return 0;
}

// Builds the triangle fan of one visible node and places its scattered objects.
static inline void DrawNode(GroundNode* n, FanCell* cell) {
    GroundBuf buf;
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
        SetFanCellTreeFade(cell, GetGroundNodeHalfSize(n), n->scale);
    }
    s32 used = 0;
    GroundList* bag = 0;
    int i;
    if (!fn_802B0124(cell)) {
        s16 bx = n->x - step;
                s16 by = n->y - step;
                bag = GetSkagBag(&used, bx, by, step * 2, GetFanCellMaterialIndex(cell));
    }
    f32 alpha = Remap(0.0f, 0.6f, 0.0f, 1.0f, n->scale);
    ValVec3 corner[5];
    fn_802B0114(&corner[0]);
    fn_802B0114(&corner[1]);
    fn_802B0114(&corner[2]);
    fn_802B0114(&corner[3]);
    fn_802B0114(&corner[4]);
    ValVec3* centerp = bag ? &corner[4] : 0;

    Vec3Storage here;
    GroundCellToWorld(&here, 0, n->x, n->y);
    if (centerp) {
        CopyVec3(centerp, &here);
    }
    u16 id;
    u16* e;
    if (1.0f != alpha) {
        Vec3Storage from;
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
    InitGroundBuf(&buf, id);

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
                corner[i].x = gGroundCellSize * (f32)(n->x + (s16)step * startX[i]);
                corner[i].z = gGroundCellSize * (f32)(n->y + (s16)step * startY[i]);
                SubtractVec3(&corner[i], &corner[i], &corner[4]);
            }
        }
        if (*edge_mid == 0xFFFF) {
            s16 mx = n->x + step * midX[i];
            s16 my = n->y + step * midY[i];
            if (1.0f == alpha) {
                *edge_mid = AddGroundVertexAt(mx, my);
            } else {
                Vec3Storage a;
                if (*first > 0xFFFD) {
                    GetGMatVertex(gGroundMaterial, &a, *first);
                } else {
                    GroundCellToWorld(&a, 0, n->x + step * startX[i], n->y + step * startY[i]);
                }
                Vec3Storage b;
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
    StoreGroundBufCount(&buf);
    EndGroundBatch(gGroundMaterial, cell, &buf, GetGroundNodeHalfSize(n), alpha);

    if (bag && (GetGroundNodeHalfSize(n) < 8 || (GetGroundNodeHalfSize(n) == 8 && n->scale > 0.5f))) {
        int material_index = GetFanCellMaterialIndex(cell);
        for (int j = 0; j < GetGroundListCount(bag); j++) {
            GroundItem* ground_item = (GroundItem*)GetGroundListItem(bag, j);
            if (ground_item->lists[material_index]) {
                Vec3Storage pos;
                AddScaledVec3(&pos, &corner[4], &corner[ground_item->corner], ground_item->t0);
                AddScaledVec3(&pos, &pos, &corner[(ground_item->corner + 1) & 3], ground_item->t1);
                if (j < used) {
                    QueueObjLoc(ground_item->lists[material_index], &pos, ground_item->kind, 1.0f);
                } else {
                    QueueObjLoc(ground_item->lists[material_index], &pos, ground_item->kind, alpha);
                }
            }
        }
    }
}

void AllocGroundWeightTable(int n) {
    s32* p = &gGroundMaskOffsets[1];
    int ofs = 0;
    for (int s = 2; s <= n; s *= 2) {
        *p = ofs;
        ofs += (s + 1) * 4;
        p++;
    }
    gGroundWeightTable = new ("wtab") u16[ofs];
}

void FreeGroundWtab(void) { FreeU16Array(&gGroundWeightTable); }

void FreeU16Array(u16** p) {
    if (*p) {
        delete[] *p;
        *p = 0;
    }
}

void SetGroundCameraQuadrant(const PlainValMatrix* cam) {
    f32 x = cam->basis.z.x;
    if (x * cam->basis.z.z > 0.0f) {
        gGroundViewQuadrant = x > 0.0f ? 3 : 0;
        return;
    }
    gGroundViewQuadrant = x > 0.0f ? 1 : 2;
}

f32 GetHorizontalDistance(const Vec* a, const Vec* b) {
    return sqrt(Sq(a->x - b->x) + Sq(a->z - b->z));
}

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


void LoadXLObjects(void) {
    ClearXLObjects();
    if (!HasSwlmap()) {
        XLAddRacingLines();
    }
    LoadAllPreloaders();
    XLEndAddObjects();
}

int HasGroundWeightTable(void) { return gGroundWeightTable != 0; }

void SetGroundLightColors(void) {
    SetRenderAmbientColor(0x555766);
    SetRenderLightColor(0xFFF5D9);
}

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
    int scale = 2;
    f32* out = &gGroundLodDistances[1];
    f32* next = &dist[1];
    for (int i = 0; i < 7; i++) {
        f32 size = *next;
        f32 d = (1.4142f * (0.5f * gGroundCellSize)) * (f32)(scale * 2 + scale);
        *out = sum;
        sum += d > size ? d : size;
        scale *= 2;
        out++;
        next++;
    }
    FillDefaultFanCells();
    gWaterLayerThreshold = 0xFA;
}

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

void PrepareGroundSceneResources(void) {
    InitSky();
    {
        ScopeTimer t("FanInfoSetVisibilityMasks");
        FanInfoSetVisibilityMasks();
    }
    LoadXLObjects();
}

void LoadGroundTrees(void) { LoadTrees(); }

void SetCurrentGroundSet(GroundSet* g);

void ApplyActiveGroundSet(void) {
    if (!gActiveGroundSet) {
        SetCurrentGroundSet(GetUMat(0));
    }
    gGroundMaterial = gActiveGroundSet->terrain;
    gGroundSetPlacer = gActiveGroundSet->objects;
    for (int i = 0; i < 4; i++) {
        SetDecalTextureName(gActiveGroundSet->layers[i].a, i);
    }
    SetSkyOrDefault(gActiveGroundSet->sky);
}

// The node split as an inline helper: its locals are inline objects (BuildVisibleGround register numbering). Name unproven.
static inline void SplitNode(GroundNode* n, f32 blend) {
    GroundNode cur;
    cur = *n;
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
    // Children go on the stack far-to-near for the view quadrant.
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
// Walks the terrain quadtree from the camera, building the visible cell batches and their scattered objects.
// PROVISIONAL: original actual cell-half-width query/name unproven.
static inline f32 GroundCellRadius(int half) {
    f32 radius = gGroundCellSize * half;
    return radius;
}

// PROVISIONAL: original complete node center/vertical-scale query unproven.
static inline f32 GroundNodeCenterScale(GroundNode* n, FanCell* cell, int half, Vec& center) {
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

void BuildVisibleGround(const PlainValMatrix* cam) {
    ApplyActiveGroundSet();
    ResetGMatGeometry(gGroundMaterial);
    ResetSetPlacer(gGroundSetPlacer);
    gGroundView.cam = *cam;
    SetGroundCameraQuadrant(&gGroundView.cam);

    f32 above = -10.0f + gGroundView.cam.origin.y - GetGroundHeightNoHint(gGroundView.cam.origin.x, gGroundView.cam.origin.z);
    gGroundDistanceBias = fn_80203FF0() + (MaxF(0.0f, above));

    f32 aspect = GetViewportAspect();
    f32 fov = GetEffectiveFov();
    f32 hfov = 2.0f * (f32)atan((f32)tan(fov / 2.0f) / aspect);
    gGroundView.coneV.tanHalf = tan(fov / 2.0f);
    f32 cosV = (f32)sin(1.5707964f - fov / 2.0f);
    gGroundView.coneV.secHalf = 1.0f / cosV;
    gGroundView.coneH.tanHalf = tan(hfov / 2.0f);
    f32 cosH = (f32)sin(1.5707964f - hfov / 2.0f);
    gGroundView.coneH.secHalf = 1.0f / cosH;
    f32 tmp;
    GetProjectionParams(&tmp, &gGroundView.znear, &gGroundView.zfar, &tmp);

    u16* root = gGroundWeightTable + gGroundMaskOffsets[MaskLevel(0x400)];
    memset(root, -1, (0x400 + 1) * 8);
    GroundNode* top = &gGroundNodeStack.nodes[gGroundNodeStack.count++];
    top->x = 0;
    top->y = 0;
    top->size = 0x400;
    top->morph_corner = 0;
    top->scale = 1.0f;
    top->edge[0] = root;
    top->edge[1] = root + 0x401;
    top->edge[2] = root + 0xC03;
    top->edge[3] = root + 0x802;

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
        Vec center;
        f32 blend;
        f32 k;
        k = GroundNodeCenterScale(n, cell, half, center);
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
            int lvl = MaskLevel(n->size);
            draw = e >= gGroundLodDistances[lvl - 1];
            if (!draw) {
                f32 f = InvLerp(gGroundLodDistances[lvl - 1], gGroundLodDistances[lvl - 2], e);
                if (1.0f < f) {
                    f = 1.0f;
                }
                f = f > 0.0f ? f : 0.0f;
                blend = Lerp(0.0f, 1.0f, f);
            }
        }

        if (draw) {
            DrawNode(n, cell);
        } else {
            int h = n->size / 2;
            if (h == 4) {
                SetFanCellTreeFade(cell, h, n->scale);
            }
            SplitNode(n, blend);
        }
    }
}

void PushGroundNode(GroundStack* s, s16 x, s16 y, s16 size, int unk6, f32 scale, u16* e0, u16* e1, u16* e3, u16* e2) {
    GroundNode* n = &s->nodes[s->count++];
    n->x = x;
    n->y = y;
    n->size = size;
    n->morph_corner = unk6;
    n->scale = scale;
    n->edge[0] = e0;
    n->edge[1] = e1;
    n->edge[2] = e2;
    n->edge[3] = e3;
}

void PushGroundNodeSize(GroundStack* s, s16 size) {
    GroundNode* n = &s->nodes[s->count++];
    n->size = size;
}

u16* GetGroundEdgeBuffer(int n) {
    u16* p = gGroundWeightTable + gGroundMaskOffsets[MaskLevel(n)];
    memset(p, -1, (n + 1) * 8);
    return p;
}

int GetGroundListCount(GroundList* l) { return l->count; }

void* GetGroundListItem(GroundList* l, int item_index) { return (u8*)l->items + item_index * 0x24; }

void StoreGroundBufCount(GroundBuf* b) { b->data[0] = b->count - 1; }

void AddGroundIndex(GroundBuf* b, u16 vertex_index) { b->Add(vertex_index); }

u16 AddGroundVertexAt(s16 x, s16 y) {
    ValVec3 p;
    p.x = x * gGroundCellSize;
    p.z = y * gGroundCellSize;
    p.y = GetHeightfieldHeight(0, p.x, p.z);
    return AddGMatVertex(gGroundMaterial, &p);
}

void InitGroundBuf(GroundBuf* b, u16 vertex_index) {
    b->count = 0;
    b->Add(0);
    b->Add(vertex_index);
}

u16 AddGroundVertex(const ValVec3* p) { return AddGMatVertex(gGroundMaterial, p); }

void GroundCellToWorld(ValVec3* out, int a, s16 x, s16 y) {
    out->x = x * gGroundCellSize;
    out->z = y * gGroundCellSize;
    out->y = GetHeightfieldHeight(a, out->x, out->z);
}

void fn_802B0114(ValVec3* v) {}

u32 GetFanCellMaterialIndex(const FanCell* c) { return (c->bits >> 6) & 7; }

u32 fn_802B0124(const FanCell* c) { return (c->bits >> 23) & 1; }

s16 GetGroundNodeHalfSize(const GroundNode* n) { return n->size / 2; }

void BuildGroundForCurrentView(void) { BuildVisibleGround(GetViewCamera(-1)); }

void DrawUIGround(void) {
    BeginGroundDraw();
    DrawGMatLayers(gGroundMaterial);
    DrawTrees();
    DrawSetPlacer(gGroundSetPlacer);
    ClearSkagOwnerFilter();
    EndGroundDraw();
}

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

void DrawGroundPlacers(void) {
    if (HasGroundWeightTable()) {
        BeginGroundDraw();
        DrawSetPlacer(gGroundSetPlacer);
        ClearSkagOwnerFilter();
        EndGroundDraw();
    }
}

void DrawWorldTrees(void) {
    if (HasGroundWeightTable()) {
        BeginGroundDraw();
        UpdateAndDrawTrees();
        EndGroundDraw();
    }
}

void SetCurrentGroundSet(GroundSet* g) {
    if (gActiveGroundSet != g) {
        ResolveSkagGrids(g->objects);
    }
    gActiveGroundSet = g;
}

static inline int InWorld(const ValVec3* p) {
    f32 half = 1024.0f * gGroundCellSize / 2.0f;
    int in = 0;
    if (p->x > -half && p->x < half && p->z > -half && p->z < half) {
        in = 1;
    }
    return in;
}

// World position to grid cell; the name is ours.
static inline int Grid(f32 v) { return v / gGroundCellSize; }
static inline FanCell* CellAt(const ValVec3* p) {
    int x = Grid(p->x);
    int z = Grid(p->z);
    return GetFanCell((s16)(x & ~7) + 4, (s16)(z & ~7) + 4, 4);
}

int fn_802B02C8(const ValVec3* p) {
    if (HasGroundWeightTable()) {
        if (InWorld(p)) {
            return !(CellAt(p)->bits & 0x1000000);
        }
        return 1;
    }
    return 0;
}

int GetGroundSurfaceType(const ValVec3* p) {
    int r = 0;
    if (HasGroundWeightTable() && gActiveGroundSet) {
        if (InWorld(p)) {
            u32 f = CellAt(p)->bits;
            r = GetGMatLayerSurface(gActiveGroundSet->terrain, (f >> 6) & 7, ((f >> 24) & 1) ^ 1);
        }
    }
    return r;
}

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

void DrawGroundSky(void) { SkyDraw(); }

s32 GetWaterLayer(void) { return waterLayer; }

int HasSwlmap(void) { return gHasSwellMap; }

int IsCrystalMode(void) { return crystalMode; }

}  // extern "C"

