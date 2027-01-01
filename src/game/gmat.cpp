// How the ground gets its textures and which surface the wheels find under them.
// 1. Read up to six layers per ground material from umat.val. Each shipped layer names two
//    numbered textures. The wheels use separate road and off-road surface codes. Most layers
//    leave both at their defaults.
// 2. Rebuild the visible ground for each view. Reserve 24 slots per patch for a vertex count
//    and the indices, then return any spare slots. Group patches by the layers they need.
// 3. Normally patches wider than eight terrain cells use a single picture of the whole terrain.
//    Without it or in crystal mode (set only by a test track), use the layer groups at all sizes.
//    Unused: swlmap.tex would also force layers at all sizes. No US track supplies it.
// 4. Draw each layer over the groups that need it. In normal drawing, the first layer in each
//    group replaces the old color. Later layers add to it. Each uses its own weight map.
//    Draw decals, then the whole-terrain picture for its group, fading it over the boundary
//    patches. The ocean surrounds the terrain unless crystal mode or swlmap.tex disables it.
//    It needs an ocean texture or the terrain picture as a fallback. Transparent objects follow.
// Talks to: umat, groundvis, gndtex, xlobj, texture, heightfld and tedash.
#include "game/bonemgr.h"
#include "game/xlobj.h"
#include "game/gndtex.h"
#include "game/mem.h"
#include "game/texture.h"
#include "game/res.h"
#include <string.h>
#include "game/common.h"
#include "game/lweight.h"
#include "game/vidsetup.h"
#include "game/gx.h"

#include "game/tedash.h"
#include "game/groundvis.h"
#include "game/heightfld.h"
#include "game/umat.h"
#include "game/gmat.h"
#include "game/faninfo.h"
#include "game/swlmap.h"
#include "game/mrender.h"

#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/plainvec.h"
#include "game/safedelete.h"


void FreeU16Array(u16** p);

#include "game/simplearray.h"
#include "game/haschild.h"

// One block of N indices and the next block of its list.
template <class T>
struct IdxBlock : SimpleArray<T> {
    // Returns the start of the next n entries and advances the block count without checking capacity.
    T* Take(int n) {
        T* p = &this->data[this->count];
        this->count += n;
        return p;
    }
    IdxBlock* next;  // offset 0xC
};

template <class T, int N, int M>
struct BlockAlloc {
    // Splits one pool into equal blocks and leaves the block list empty.
    // The gmat allocator uses 84 blocks of 512 indices apiece.
    BlockAlloc(void) : blocks(M) {
        pool = new ("idxbuf[]") T[blocks.cap * N];
        for (int i = 0; i < blocks.cap; i++) {
            T* p = &pool[i * N];
            IdxBlock<T>* b = blocks.Add();
            b->data = p;
            b->cap = N;
            b->count = 0;
        }
        blocks.count = 0;
    }
    // Releases the shared ground index pool and clears its pointer before the block descriptors are destroyed.
    ~BlockAlloc(void) { FreeU16Array((u16**)&pool); }
    // BeginGroundBatch takes an empty, unlinked index block here.
    // A full pool returns null.
    IdxBlock<T>* Get(void) {
        IdxBlock<T>* b = 0;
        if (blocks.HasRoom()) {
            b = blocks.Add();
            b->count = 0;
            b->next = 0;
        }
        return b;
    }
    // One allocation of blocks.cap * N entries, split among the blocks.
    T* pool;                       // offset 0x0
    // Block headers; count is how many Get has handed out since ResetBlockCount.
    DynamicSimpleArray<IdxBlock<T> > blocks;  // offset 0x4
};

typedef IdxBlock<s16> GBlock;
typedef BlockAlloc<s16, 0x200, 0x54> GAllocator;

namespace {

struct GTex {
    s32 tex;    // offset 0x0
    // u and v scales: tune table texN_uscale and vscale, else 0.2 (tex1), 0.05 (tex2); only layer 0 ones are used.
    f32 u;      // offset 0x4
    f32 v;      // offset 0x8
    // Texture number k - 1; never read.
    s32 index;  // offset 0xC
    // Sets the two texture scales and layer texture index, leaving the texture handle unchanged.
    void Set(f32 nu, f32 nv, int i) {
        u = nu;
        v = nv;
        index = i;
    }
};

struct GLayer {
    GLayer(void);
    void Load(ValueNode* ground, const char* mname, ValueNode* tune);
    // Does no texture cleanup here. The ground material already released the active layers' texture handles.
    ~GLayer(void) {}
    u8 pad0[4];
    // The ground table's tex1, tex2, ... in order. Room for 6, but Load has u/v scales for only 2, and every US ground
    // layer has exactly tex1 and tex2.
    FixedSimpleArray<GTex, 6> texs;  // offset 0x4
    // Unused: name of the matN child; only the tile editor shows it, and nothing enters that mode.
    const char* name;         // offset 0x70
    s32 surface[2];           // offset 0x74: on road, off road
    // Unused: "detail_tex" (default potato.tex); only the never-entered tile editor's layer view binds it.
    s32 detail;               // offset 0x7C
};

// A morphing size-8 ground node's fan, drawn again over the ground in the world map texture at 1 - its morph alpha.
struct GStrip {
    // A batch's index array; DrawWorldMap draws its first fan.
    u16* idx;   // offset 0x0
    // World map strength over the strip: 1 - the node's alpha.
    f32 alpha;  // offset 0x4
};

// Index blocks of one layer mask, newest first.
// The array in GMat is filled by the inline ctor; Clear assigns a zeroed plain base.
struct GListData {
    GBlock* head;  // offset 0x0
};

struct GList : GListData {
    // Starts each of the material's 65 index lists with no blocks attached.
    GList(void) { head = 0; }
    // Drops the list's block chain during geometry reset, leaving the index storage in the shared pool.
    void Clear(void) { GListData::operator=(GListData()); }
    // Tests for a missing head block so the layer draw can skip an empty list.
    bool Empty(void) { return head == 0; }
    // Returns the first block for traversal of the world map or a ground layer's index chain.
    GBlock* Head(void) { return head; }
};

// The frame's vertices; the storage is taken from the frame memory again each time.
struct GVerts : SimpleArray<ValVec3> {
    // Requests frame storage for n ground vertices and resets the vertex count to zero.
    void Alloc(int n) {
        data = (ValVec3*)AllocFrameData(n * sizeof(ValVec3));
        cap = n;
        count = 0;
    }
};

}  // namespace

struct GMat {
    GMat(ValueNode* node, ValueNode* tune);
    void LoadMaps(ValueNode* node);
    const char* LayerName(int i);
    ~GMat(void);
    // GMat calls this hook even with no vertices. Texture and layer setup require a positive vertex count.
    void DrawBegin(void) {}  // empty in the game.
    void LoadTexScales(void);
    void DrawWorldMapAndOcean(void);
    void Draw(void);
    u8 showOcean;                     // offset 0x0: no swlmap and crystal mode off
    // 1 with no world map, a swlmap or crystal mode: coarse batches then keep their layer mask.
    u8 merged;                        // offset 0x1
    // "worldmap" texture of the gmat table, -2 without one.
    s32 worldmap;                     // offset 0x4
    // "oceanmap" texture (default oceanmap.tex); the world map when that does not load.
    s32 oceanmap;                     // offset 0x8
    // Ground layers mat1, mat2, ...; layer i is drawn over the lists whose mask has bit i.
    FixedSimpleArray<GLayer, 6> layers;      // offset 0xC
    // Vertices of the visible ground, up to 0x3000, indexed by u16.
    GVerts verts;                     // offset 0x318
    // Fading batches DrawWorldMap draws again, emptied after each draw.
    FixedSimpleArray<GStrip, 0xC0> strips;   // offset 0x324
    u32 pad930;
    // One per layer mask (bits & 63). The layers skip list 0, which DrawWorldMap draws; 64 stays empty.
    GList lists[65];                  // offset 0x934
    // List of the batch open between BeginGroundBatch and EndGroundBatch.
    GList* pending;                   // offset 0xA38
    // "name" of the gmat table; FindGMatByName matches it.
    const char* name;                 // offset 0xA3C
};

u32 gGmatTriangleCount;  // gmat triangles
u32 gWorldMapTriangleCount;  // world map triangles
GAllocator* gGmatAllocator;
FixedSimpleArray<GMat*, 32> gGroundMaterials;
static ValVec3 gOceanCorners[8];  // ocean corners
const f32 kWorldScale = 2;

// Loads a named ground texture if the resource exists or returns -2 for a missing name or file.
s32 LoadGroundTexture(const char* name) { return LoadOptionalTexture(name); }

// Releases a ground texture unless its handle is already -2, then leaves the slot at -2.
void ForgetGroundTexture(s32* tex) { ForgetOptionalTexture(tex); }

// Reads crystal_mode (default off). When on, it suppresses the first texture's alpha panic and the ocean.
int GetCrystalMode(void) { return GetUMatGlobalParams()->GetBool("crystal_mode", 0); }

// Only their strings survive in the game.
void GMatDebug1(void) {
    GamePanic("layerset");
    GamePanic("ground_material");
}

// Allocates the shared ground batch pool with 84 blocks of 512 signed 16-bit indices each.
void CreateGmatAllocator(void) { gGmatAllocator = new ("gmat-tba") GAllocator; }

// Deletes the shared ground index allocator if present and clears its global pointer.
void FreeGmatAllocator(void) { SafeDelete(gGmatAllocator); }

// Rewinds the pool to its first block for a new ground build without freeing any indices.
void ResetBlockCount(void) { gGmatAllocator->blocks.count = 0; }

// Registers both triangle counters only if swlmap.tex is absent, then always creates the ground allocator.
void InitGmat(void) {
    AddTedashStat("last-gmat-tris", &gGmatTriangleCount);
    AddTedashStat("last-wmap-tris", &gWorldMapTriangleCount);
    CreateGmatAllocator();
}

// Forgets each layer's detail texture and textures, then worldmap and oceanmap; oceanmap only when it is not worldmap.
inline GMat::~GMat(void) {
    GLayer* layer;
    int k;
    for (int j = 0; j < layers.count; j++) {
        layer = &layers[j];
        ForgetGroundTexture(&layer->detail);
        for (k = 0; k < layer->texs.count; k++) {
            ForgetGroundTexture(&layer->texs[k].tex);
        }
        layer->texs.count = 0;
    }
    layers.count = 0;
    if (oceanmap == worldmap) {
        oceanmap = -2;
    }
    ForgetGroundTexture(&worldmap);
    ForgetGroundTexture(&oceanmap);
}

// ShutdownGroundVis frees the allocator, deletes the ground materials and clears their count.
void FreeGroundMaterials(void) {
    FreeGmatAllocator();
    for (int i = 0; i < gGroundMaterials.count; i++) {
        delete gGroundMaterials[i];
    }
    gGroundMaterials.count = 0;
}

// Try the detail texture, then require each numbered texture up to the first gap. There are
// only two pairs of texture scales. Unless overridden, use surface code 0 on the road and
// surface code 2 off the road.
inline void GLayer::Load(ValueNode* ground, const char* mname, ValueNode* tune) {
    f32 u[2] = {0.2f, 0.05f};
    f32 vertical_scale[2] = {0.2f, 0.05f};
    if (tune) {
        u[0] = tune->GetFloat("tex1_uscale");
        u[1] = tune->GetFloat("tex2_uscale");
        vertical_scale[0] = tune->GetFloat("tex1_vscale");
        vertical_scale[1] = tune->GetFloat("tex2_vscale");
    }
    detail = LoadGroundTexture(ground->GetString("detail_tex", "potato.tex"));
    for (int k = 1;; k++) {
        char tname[16];
        SafeSprintf(tname, 16, "tex%d", k);
        if (!ground->Has(tname)) {
            break;
        }
        const char* file = ground->GetValue(tname);
        GTex* t = texs.Add();
        t->Set(u[k - 1], vertical_scale[k - 1], k - 1);
        t->tex = LoadTextureWithLoader(LoadGroundTexture, file);
        if (t->tex == -2) {
            GamePanic("gmat: Texture %s does not exist.", file);
        }
        if (k == 1 && t->tex != -2 && HasTextureZHint(t->tex) && !GetCrystalMode()) {
            GamePanic("gmat: texture #1 (\"%s\") has alpha enabled, would be ignored.", file);
        }
    }
    name = mname;
    memset(surface, 0, sizeof(surface));
    surface[1] = ground->GetInt("offroad_surface_type", 2);
    surface[0] = ground->GetInt("onroad_surface_type", 0);
}

// Returns the layer name for an index in range, or "<unknown>" otherwise.
inline const char* GMat::LayerName(int i) {
    if (i >= 0 && i < layers.count) {
        return layers[i].name;
    }
    return "<unknown>";
}

// Loads the world and ocean maps for the GMat constructor, reusing the world map
// when the ocean texture load returns -2.
inline void GMat::LoadMaps(ValueNode* node) {
    name = node->GetValue("name");
    worldmap = LoadGroundTexture(node->GetString("worldmap", 0));
    oceanmap = LoadGroundTexture(node->GetString("oceanmap", "oceanmap.tex"));
    if (oceanmap == -2) {
        oceanmap = worldmap;
    }
}

// Builds a ground material from node: a layer from the "ground" table of each of mat1, mat2, ... until one is
// missing, then "name", "worldmap" and "oceanmap".
inline GMat::GMat(ValueNode* node, ValueNode* tune) {
    showOcean = !HasSwlmap() && !GetCrystalMode();
    ValueNode* ground;
    for (int i = 1;; i++) {
        char mat[16];
        SafeSprintf(mat, 16, "mat%d", i);
        if (!HasChild(node, mat)) {
            break;
        }
        if (HasChild(node->FindChild(mat), "ground")) {
            ground = node->FindChild(mat)->FindChild("ground");
            const char* mname = node->FindChild(mat)->GetName();
            layers.Add()->Load(ground, mname, tune);
        } else {
            GamePanic("gmat: umat table: %s does not contain ground subtable", mat);
        }
    }
    if (layers.count == 0) {
        // name is not set yet: LoadMaps sets it after.
        GamePanic("gmat: mat %s contains no layers", name);
    }
    LoadMaps(node);
}

// InitUMatFromNode adds a ground material only if the list has room.
void CreateGMaterial(ValueNode* node, ValueNode* tune) {
    if (!gGroundMaterials.HasRoom()) {
        return;
    }
    GMat* g = new ("umat-gmaterial") GMat(node, tune);
    gGroundMaterials.Push(g);
}

// Only their strings survive in the game.
void GMatDebug2(void) {
    GamePanic("resource");
    GamePanic("GroundLayer: Can't load %s");
    GamePanic("GMatTGASet");
}

// Calls the supplied texture loader with the name unchanged and returns its handle or failure value.
s32 LoadTextureWithLoader(s32 (*load)(const char*), const char* name) { return load(name); }

// The texture count starts at zero in each of six layer slots. Load fills the active slots from mat entries.
GLayer::GLayer(void) {}

// Returns the ground material called name (case ignored), or 0 (InitUMatFromNode calls it after CreateGMaterial).
GMat* FindGMatByName(const char* name) {
    GMat* g = 0;
    for (int i = 0; i < gGroundMaterials.count; i++) {
        GMat* material = gGroundMaterials[i];
        if (strcasecmp(name, material->name) == 0) {
            g = material;
            break;
        }
    }
    return g;
}

// Empties g's ground geometry before each ground build (fresh frame-memory vertices, lists, strips, triangle counts)
// and sets merged when there is no world map, a swlmap or crystal mode (BuildVisibleGround calls it).
void ResetGMatGeometry(GMat* g) {
    gWorldMapTriangleCount = 0;
    gGmatTriangleCount = 0;
    g->verts.Alloc(0x3000);
    ResetXLStrips();
    ResetBlockCount();
    for (int i = 0; i < 65; i++) {
        g->lists[i].Clear();
    }
    g->pending = 0;
    g->strips.count = 0;
    bool merged = g->worldmap == -2 || HasSwlmap() || IsCrystalMode();
    g->merged = merged;
}

// A null g gives 0. When the buffer is full, the vertex is dropped and the last index is given again.
u32 AddGMatVertex(GMat* g, const ValVec3* v) {
    if (!g) {
        return 0;
    }
    if (g->verts.HasRoom()) {
        g->verts.Push(*v);
    }
    // Ground batches store vertex indices as u16, so the index is cut to 16 bits even though the result is a u32.
    return (u16)(g->verts.count - 1);
}

// Takes 24 index slots into out from g's list for in's material bits (list 0 when the half size is over 4 and g is
// not merged), adding a block when needed; returns whether it got them.
int BeginGroundBatch(GMat* g, GBatch* out, FanCell* in, s16 half) {
    if (!g) {
        return false;
    }
    int key;
    if (half <= 4 || g->merged) {
        key = in->bits & 63;
    } else {
        key = 0;
    }
    GAllocator* allocator = gGmatAllocator;
    s16* indices = 0;
    GList* list = &g->lists[key];
    GBlock* head = list->head;
    if (!head || !head->HasRoom(24)) {
        GBlock* block = allocator->Get();
        if (block) {
            block->next = list->head;
            list->head = block;
            indices = block->Take(24);
        }
    } else {
        indices = head->Take(24);
    }
    if (indices) {
        out->idx = (u16*)indices;
        out->count = 24;
    }
    bool ok = indices != 0;
    if (ok) {
        g->pending = list;
    }
    return ok;
}

// Ends the pending ground batch: takes the unused part of its 24 entries off the block's count, adds a strip with
// alpha 1 - alpha for half size 4 (a size-8 node) when the alpha is under 1 (and there is room), and adds the
// batch's index array to the cell's items.
void EndGroundBatch(GMat* g, FanCell* ctx, GBatch* batch, s16 half, f32 alpha) {
    if (!g) {
        return;
    }
    u16* idx = batch->idx;
    GList* pending_list = g->pending;
    u16 used = batch->used;
    GBlock* head = pending_list->head;
    head->count -= 24 - used;
    g->pending = 0;
    int fade = half == 4 && alpha < 1.0f;
    if (fade) {
        if (g->strips.HasRoom()) {
            GStrip* strip = g->strips.Add();
            strip->alpha = 1.0f - alpha;
            strip->idx = idx;
        }
    }
    AddStripToCellItems(ctx, &idx);
}

// Draws g's world map in its worldmap texture: list 0's blocks at alpha 1, then each queued strip at its own alpha.
static inline void DrawWorldMap(GMat* g) {
    GStrip* strip;
    ValVec3* verts;
    int n;
    int i;
    s32 tex = g->worldmap;
    ValVec3 m;
    m.z = 1.0f;
    m.x = 1.0f / (1024.0f * kWorldScale);
    m.y = 0.0f;
    ApplyBoneCmd(NewBoneVectorCmd(1, &m, 1));
    BeginTexturedDrawWorld(GetSwlMapTexture());
    BeginMapMaterial(tex);
    verts = g->verts.At(0);
    n = g->verts.Count();
    for (GBlock* block = g->lists[0].Head(); block; block = block->next) {
        DrawGroundFansAlpha(verts, n, (u16*)block->At(0), block->Count());
    }
    for (i = 0; i < g->strips.Count(); ++i) {
        strip = g->strips.At(i);
        m.z = strip->alpha;
        ApplyBoneCmd(NewBoneVectorCmd(1, &m, 1));
        DrawGroundFansAlpha(verts, n, strip->idx, strip->idx[0] + 1);
    }
    EndMapMaterial();
    EndTexturedDraw();
}

// Draws the ocean in oceanmap as fans over 8 heightfield points: 4 at +-(1024 * kWorldScale / 2 - 2) and 4 at
// +-2048 * kWorldScale.
static inline void DrawOcean(GMat* g) {
    f32 scale;
    f32 far;
    f32 z;
    f32 y;
    f32 x;
    s32 tex = g->oceanmap;
    if (tex == g->worldmap) {
        scale = 1.0f / (1024.0f * kWorldScale);
    } else {
        scale = 8.0f / (1024.0f * kWorldScale);
    }
    ValVec3 m;
    m.x = scale;
    m.y = 0.0f;
    m.z = 1.0f;
    ApplyBoneCmd(NewBoneVectorCmd(1, &m, 1));
    BeginTexturedDrawWorld(GetSwlMapTexture());
    BeginMapMaterial(tex);
    ValVec3* c = gOceanCorners;
    for (int k = 0; k < 4; k++, c++) {
        f32 signX = (f32)((k & 1) ? -1 : 1);
        x = signX * (-2.0f + 1024.0f * kWorldScale / 2.0f);
        f32 signZ = (f32)((k & 2) ? -1 : 1);
        z = signZ * (-2.0f + 1024.0f * kWorldScale / 2.0f);
        y = GetHeightfieldHeight(0, x, z);
        c->x = x;
        c->y = y;
        c->z = z;
    }
    far = 2048.0f * kWorldScale;
    c = &gOceanCorners[4];
    for (int k = 4; k < 8; k++, c++) {
        f32 fz = (f32)((k & 1) ? -1 : 1) * far;
        f32 fx = (f32)((k & 2) ? -1 : 1) * far;
        f32 fy = GetHeightfieldHeight(0, fz, fx);
        c->x = fz;
        c->y = fy;
        c->z = fx;
    }
    u16 idx[14] = {6, 0, 2, 6, 4, 5, 1, 6, 3, 1, 5, 7, 6, 2};
    DrawGroundFansAlpha(gOceanCorners, 8, idx, 14);
    EndMapMaterial();
    EndTexturedDraw();
}

// GMat::Draw checks the world map and ocean separately, then clears
// the strip count even if neither draws.
inline void GMat::DrawWorldMapAndOcean(void) {
    if (lists[0].head && worldmap != -2) {
        DrawWorldMap(this);
    }
    if (showOcean && oceanmap != -2) {
        DrawOcean(this);
    }
    strips.count = 0;
}

// Puts the first layer's texture u and v scales (z 1/2048) in bone vectors 1 and 2 (Draw calls it before drawing).
inline void GMat::LoadTexScales(void) {
    ValVec3 v[2];
    FixedSimpleArray<GTex, 6>* texs = &layers.At(0)->texs;
    for (int k = 0; k < texs->Count(); k++) {
        v[k].x = texs->At(k)->u;
        v[k].y = texs->At(k)->v;
        v[k].z = 1.0f / 2048.0f;
    }
    ApplyBoneCmd(NewBoneVectorCmd(1, v, 2));
}

// Draws the ground when it has vertices: each layer over the lists holding it (fog off), then DrawPrio999Decals,
// the world map and ocean, and the transparent objects.
inline void GMat::Draw(void) {
    DrawBegin();
    if (verts.Count() > 0) {
        LoadTexScales();
        s32 old = SetFogEnabled(0);
        if (gDebugGroundLayerDraw) {
            BeginTexturedDrawWorld(worldmap);
        } else {
            BeginTexturedDrawWorld(GetSwlMapTexture());
        }
        BeginGroundMaterial(IsCrystalMode());
        for (int i = 0; i < layers.Count(); i++) {
            FixedSimpleArray<GTex, 6>* texs = &layers.At(i)->texs;
            if (gDebugGroundLayerDraw) {
                SetGroundLayerTexture(layers.At(i)->detail, 1);
                SetGroundLayerTexture(GetWeightTexture(i), 2);
            } else {
                for (int k = 0; k < texs->Count(); k++) {
                    SetGroundLayerTexture(texs->At(k)->tex, k + 1);
                }
                SetGroundLayerTexture(GetWeightTexture(i), 3);
            }
            ValVec3* points = verts.At(0);
            int n = verts.Count();
            int bit = 1 << i;
            for (u32 m = bit; m < 65; m++) {
                GList* draw_list = &lists[m];
                if ((m & bit) && !draw_list->Empty()) {
                    bool first = ((bit - 1) & m) == 0;
                    for (GBlock* block = draw_list->Head(); block; block = block->next) {
                        int index_count = block->Count();
                        if (index_count > 0) {
                            DrawGroundLayer(points, n, (u16*)block->At(0), index_count, first, i);
                        }
                    }
                }
            }
            if (gDebugGroundLayerDraw) {
                SetGroundLayerTexture(-1, 1);
                SetGroundLayerTexture(-1, 2);
            } else {
                for (int k = 0; k < texs->Count(); k++) {
                    SetGroundLayerTexture(-1, k + 1);
                }
                SetGroundLayerTexture(-1, 3);
            }
        }
        EndGroundMaterial();
        EndTexturedDraw();
        SetFogEnabled(old);
        DrawPrio999Decals(verts.At(0), verts.Count());
        DrawWorldMapAndOcean();
        DrawTransparentObjects(verts.At(0), verts.Count());
    }
}

// With vertices, draws layers and decals, checks the map and ocean, then draws transparencies. The UI path is unused.
void DrawGMatLayers(GMat* g) { g->Draw(); }

// Copies a vertex from the material's ground mesh by index for node construction, without checking bounds.
void GetGMatVertex(GMat* g, ValVec3* out, int vertex_index) { *out = g->verts[vertex_index]; }

// Unused mode 21 would check and loop over the layer count while the dropdown timer is waiting.
int GetLayerCount(GMat* g) { return g->layers.count; }

// Unused terrain editor would get the layer name or "<unknown>" for a negative or out-of-range index.
const char* GetGMatLayerName(GMat* g, int layer_index) { return g->LayerName(layer_index); }

// Returns zero for an out-of-range layer. Otherwise indexes that layer's surface array with offroad unchecked.
s32 GetGMatLayerSurface(GMat* g, int layer, int offroad) {
    if (layer >= 0 && layer < g->layers.count) {
        return g->layers[layer].surface[offroad];
    }
    return 0;
}
