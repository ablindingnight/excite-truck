// Ground materials (0x802B0628-0x802B1D38): "umat" ground materials from the world's material table. Each
// material ("matN" with a "ground" subtable) is a layer of up to six blended textures with uv scales, a
// detail texture and on/off-road surface types. Per frame the ground builder adds vertices and 24-index
// triangle batches into 65 lists keyed by layer mask; drawing walks the layers and their lists, then draws
// the world map tint and the ocean quad. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/plainvec.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
int SafeSprintf(char* dst, int n, const char* fmt, ...);
void GamePanic(const char* fmt, ...);  // fatal
int ResourceExists(const char* name);       // file exists
s32 LoadTextureByName(const char* name, int flags);
void gxForgetTexture(s32 tex);
int HasTextureZHint(s32 tex);  // texture has alpha
ValueNode* GetUMatGlobalParams(void);
int HasSwlmap(void);
int IsCrystalMode(void);
void AddTedashStat(const char* name, s32* value);
void* fn_802CFFA0(u32 size);  // frame allocation
void ResetXLStrips(void);
void AddStripToCellItems(void* ctx, void* batch);
s32 SetFogEnabled(s32 mode);
s32 GetSwlMapTexture(void);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
void BeginGroundMaterial(int);  // u8 prepass in gndtex.cpp: retail passes IsCrystalMode's int without truncating
void EndGroundMaterial(void);
void SetGroundLayerTexture(s32 tex, int stage);
s32 GetWeightTexture(int layer);
void DrawGroundLayer(void* verts, int nverts, u16* idx, int n, int first, int layer);
void DrawPrio999Decals(void* verts, int n);
void DrawTransparentObjects(void* verts, int n);
struct BoneCmd;
BoneCmd* NewBoneVectorCmd(int start, const BVec* v, int n);
void ApplyBoneCmd(BoneCmd* c);
void BeginOceanMaterial(s32 tex);
void DrawGroundFansAlpha(void* verts, int nverts, const u16* idx, int n);
void EndOceanMaterial(void);
f32 GetHeightfieldHeight(int a, f32 x, f32 z);  // ground height
s32 fn_802B110C(s32 (*load)(const char*), const char* name);
int strcasecmp(const char* a, const char* b);
}

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);
void operator delete(void* p);
void operator delete[](void* p);

template <class T>
void SafeDeleteArray(T*& p);
extern "C" void FreeU16Array(s16** p);

template <class T>
struct IdxBlock {
    IdxBlock(void) {
        data = 0;
        cap = 0;
        count = 0;
    }
    ~IdxBlock(void) {
        if (this) {
            data = 0;
            count = 0;
            cap = 0;
        }
    }
    T* At(int i);
    int Count(void);
    bool Fits(int n) const { return count + n <= cap; }
    T* Take(int n) {
        T* p = &data[count];
        count += n;
        return p;
    }
    T* data;         // offset 0x0
    s32 count;       // offset 0x4
    s32 cap;         // offset 0x8
    IdxBlock* next;  // offset 0xC
};

template <class T>
struct DynVec {
    bool Room(void) const { return count + 1 <= cap; }
    T* Next(void) { return &data[count++]; }
    DynVec(int n, const char* tag = "dsa_buf") {
        data = new (tag) T[n];
        cap = n;
        count = 0;
        buf = data;
    }
    ~DynVec(void) {
        delete[] buf;
        if (this) {
            data = 0;
            count = 0;
            cap = 0;
        }
    }
    T* data;    // offset 0x0
    s32 count;  // offset 0x4
    s32 cap;    // offset 0x8
    T* buf;     // offset 0xC
};

template <class T, int N, int M>
struct BlockAlloc {
    BlockAlloc(void) : blocks(M) {
        pool = new ("idxbuf[]") T[blocks.cap << 9];
        for (int i = 0; i < blocks.cap; i++) {
            T* p = &pool[i * N];
            IdxBlock<T>* b = &blocks.data[blocks.count++];
            b->data = p;
            b->cap = N;
            b->count = 0;
        }
        blocks.count = 0;
    }
    ~BlockAlloc(void) { FreeU16Array(&pool); }
    IdxBlock<T>* Get(void) {
        IdxBlock<T>* b = 0;
        if (blocks.Room()) {
            b = blocks.Next();
            b->count = 0;
            b->next = 0;
        }
        return b;
    }
    T* pool;                       // offset 0x0
    DynVec<IdxBlock<T> > blocks;  // offset 0x4
};

typedef IdxBlock<s16> GBlock;
typedef BlockAlloc<s16, 0x200, 0x54> GAllocator;

#include "game/vecbase.h"
#include "game/haschild.h"

template <class T, int N>
struct InlineVec : VecBase<T> {
    InlineVec(void) : VecBase<T>(buf, N) {}
    int Count(void);
    T* At(int i);
    T* Next(void) { return &this->data[this->count++]; }
    T buf[N];  // offset 0xC
};

template <class T>
void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

namespace {

// GVec: valvec3.h's ValVec3.
struct GTex {
    s32 tex;    // offset 0x0
    f32 u;      // offset 0x4
    f32 v;      // offset 0x8
    s32 index;  // offset 0xC
    void Set(f32 nu, f32 nv, int i) {
        u = nu;
        v = nv;
        index = i;
    }
};

struct GLayer {
    GLayer(void);
    void Load(ValueNode* ground, const char* mname, ValueNode* tune);
    ~GLayer(void) {}
    u8 pad0[4];
    InlineVec<GTex, 6> texs;  // offset 0x4
    const char* name;         // offset 0x70
    s32 surface[2];           // offset 0x74: on road, off road
    s32 detail;               // offset 0x7C
};

struct GVerts {
    bool Fits(int n) const { return count + n <= cap; }
    GVerts(void) {
        data = 0;
        cap = 0;
        count = 0;
    }
    ~GVerts(void) {
        if (this) {
            data = 0;
            count = 0;
            cap = 0;
        }
    }
    ValVec3* At(int i);
    int Count(void);
    ValVec3* data;  // offset 0x0
    s32 count;   // offset 0x4
    s32 cap;     // offset 0x8
};

// A see-through strip of the ocean: drawn again with its own alpha.
struct GStrip {
    u16* idx;   // offset 0x0
    f32 alpha;  // offset 0x4
};

// Index blocks of one layer mask, newest first.
// The array in GMat is filled by the inline ctor; the reset in ResetGMatGeometry assigns a zeroed plain base.
struct GListData {
    GBlock* head;  // offset 0x0
};

struct GList : GListData {
    GList(void) { head = 0; }
    void Clear(void) { head = 0; }
    bool Empty(void);
    GBlock* Head(void);
};

struct GBatch {
    u16* idx;    // offset 0x0
    u16 used;    // offset 0x4
    u16 count;   // offset 0x6
    u32 flags;   // offset 0x8
};

}  // namespace

template <class T>
inline void ClearRange(T* p, T* end) {
    for (; p < end; p++) {
        p->head = 0;
    }
}

struct GMat {
    GMat(ValueNode* node, ValueNode* tune);
    void LoadMaps(ValueNode* node);
    const char* LayerName(int i);
    ~GMat(void);
    u8 crystal;                       // offset 0x0
    u8 merged;                        // offset 0x1
    s32 worldmap;                     // offset 0x4
    s32 oceanmap;                     // offset 0x8
    InlineVec<GLayer, 6> layers;      // offset 0xC
    GVerts verts;                     // offset 0x318
    InlineVec<GStrip, 0xC0> strips;   // offset 0x324
    u32 pad930;
    GList lists[65];                  // offset 0x934
    GList* pending;                   // offset 0xA38
    const char* name;                 // offset 0xA3C
};


s32 gGmatTriangleCount;  // gmat triangles
s32 gWorldMapTriangleCount;  // world map triangles
GAllocator* gGmatAllocator;
extern bool gDebugGroundLayerDraw;  // draw debug
InlineVec<GMat*, 32> gGroundMaterials;
static ValVec3 gOceanCorners[8];  // ocean corners
const f32 kWorldScale = 2;


extern "C" {

s32 LoadGroundTexture(const char* name) {
    bool ok = false;
    if (name && ResourceExists(name)) {
        ok = true;
    }
    if (ok) {
        return LoadTextureByName(name, 0);
    }
    return -2;
}

void ForgetGroundTexture(s32* tex) {
    if (*tex != -2) {
        gxForgetTexture(*tex);
        *tex = -2;
    }
}

int GetCrystalMode(void) { return GetUMatGlobalParams()->GetBool("crystal_mode", 0); }

// Only their strings survive in the game.
void GMatDebug1(void) {
    GamePanic("layerset");
    GamePanic("ground_material");
}

void CreateGmatAllocator(void) { gGmatAllocator = new ("gmat-tba") GAllocator; }

void FreeGmatAllocator(void) { SafeDelete(gGmatAllocator); }

void ResetBlockCount(void) { gGmatAllocator->blocks.count = 0; }

void InitGmat(void) {
    AddTedashStat("last-gmat-tris", &gGmatTriangleCount);
    AddTedashStat("last-wmap-tris", &gWorldMapTriangleCount);
    CreateGmatAllocator();
}

inline GMat::~GMat(void) {
    GLayer* l;
    int k;
    for (int j = 0; j < layers.count; j++) {
        l = &layers.data[j];
        ForgetGroundTexture(&l->detail);
        for (k = 0; k < l->texs.count; k++) {
            ForgetGroundTexture(&l->texs.data[k].tex);
        }
        l->texs.count = 0;
    }
    layers.count = 0;
    if (oceanmap == worldmap) {
        oceanmap = -2;
    }
    ForgetGroundTexture(&worldmap);
    ForgetGroundTexture(&oceanmap);
}

void FreeGroundMaterials(void) {
    FreeGmatAllocator();
    for (int i = 0; i < gGroundMaterials.count; i++) {
        delete gGroundMaterials.data[i];
    }
    gGroundMaterials.count = 0;
}

inline void GLayer::Load(ValueNode* ground, const char* mname, ValueNode* tune) {
    f32 u[2] = {0.2f, 0.05f};
    f32 v[2] = {0.2f, 0.05f};
    if (tune) {
        u[0] = tune->GetFloat("tex1_uscale");
        u[1] = tune->GetFloat("tex2_uscale");
        v[0] = tune->GetFloat("tex1_vscale");
        v[1] = tune->GetFloat("tex2_vscale");
    }
    detail = LoadGroundTexture(ground->GetString("detail_tex", "potato.tex"));
    for (int k = 1;; k++) {
        char tname[16];
        SafeSprintf(tname, 16, "tex%d", k);
        if (!ground->Has(tname)) {
            break;
        }
        const char* file = ground->GetValue(tname);
        GTex* t = texs.Next();
        t->Set(u[k - 1], v[k - 1], k - 1);
        t->tex = fn_802B110C(LoadGroundTexture, file);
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

/* Helper name unproven */
inline const char* GMat::LayerName(int i) {
    if (i >= 0 && i < layers.count) {
        return layers.data[i].name;
    }
    return "<unknown>";
}

/* Helper name unproven */
inline void GMat::LoadMaps(ValueNode* node) {
    name = node->GetValue("name");
    worldmap = LoadGroundTexture(node->GetString("worldmap", 0));
    oceanmap = LoadGroundTexture(node->GetString("oceanmap", "oceanmap.tex"));
    if (oceanmap == -2) {
        oceanmap = worldmap;
    }
}

inline GMat::GMat(ValueNode* node, ValueNode* tune) {
    crystal = !HasSwlmap() && !GetCrystalMode();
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
            layers.Next()->Load(ground, mname, tune);
        } else {
            GamePanic("gmat: umat table: %s does not contain ground subtable", mat);
        }
    }
    if (layers.count == 0) {
        GamePanic("gmat: mat %s contains no layers", name);
    }
    LoadMaps(node);
}

void CreateGMaterial(ValueNode* node, ValueNode* tune) {
    if (!gGroundMaterials.Fits(1)) {
        return;
    }
    GMat* g = new ("umat-gmaterial") GMat(node, tune);
    *gGroundMaterials.Next() = g;
}

// Only their strings survive in the game.
void GMatDebug2(void) {
    GamePanic("resource");
    GamePanic("GroundLayer: Can't load %s");
    GamePanic("GMatTGASet");
}

s32 fn_802B110C(s32 (*load)(const char*), const char* name) { return load(name); }

}  // extern "C"

GLayer::GLayer(void) {}

extern "C" {

GMat* FindGMatByName(const char* name) {
    GMat* g = 0;
    for (int i = 0; i < gGroundMaterials.count; i++) {
        GMat* m = gGroundMaterials.data[i];
        if (strcasecmp(name, m->name) == 0) {
            g = m;
            break;
        }
    }
    return g;
}

void ResetGMatGeometry(GMat* g) {
    gWorldMapTriangleCount = 0;
    gGmatTriangleCount = 0;
    g->verts.data = (ValVec3*)fn_802CFFA0(0x24000);
    g->verts.cap = 0x3000;
    g->verts.count = 0;
    ResetXLStrips();
    ResetBlockCount();
    for (int i = 0; i < 65; i++) {
        (GListData&)g->lists[i] = GListData();
    }
    bool merged = false;
    g->pending = 0;
    g->strips.count = 0;
    if (g->worldmap == -2 || HasSwlmap() || IsCrystalMode()) {
        merged = true;
    }
    g->merged = merged;
}

u16 AddGMatVertex(GMat* g, const ValVec3* v) {
    if (!g) {
        return 0;
    }
    if (g->verts.Fits(1)) {
        g->verts.data[g->verts.count++] = *v;
    }
    return g->verts.count - 1;
}

int BeginGroundBatch(GMat* g, GBatch* out, GBatch* in, int layer) {
    if (!g) {
        return false;
    }
    int key;
    if (layer <= 4 || g->merged) {
        key = in->flags & 63;
    } else {
        key = 0;
    }
    GAllocator* a = gGmatAllocator;
    s16* p = 0;
    GList* list = &g->lists[key];
    GBlock* head = list->head;
    if (!head || !head->Fits(24)) {
        GBlock* b = a->Get();
        if (b) {
            b->next = list->head;
            list->head = b;
            p = b->Take(24);
        }
    } else {
        p = head->Take(24);
    }
    if (p) {
        out->idx = (u16*)p;
        out->count = 24;
    }
    bool ok = p != 0;
    if (ok) {
        g->pending = list;
    }
    return ok;
}

void EndGroundBatch(GMat* g, void* ctx, GBatch* b, int layer, f32 alpha) {
    if (!g) {
        return;
    }
    u16* idx = b->idx;
    GList* l = g->pending;
    u16 used = b->used;
    GBlock* head = l->head;
    head->count -= 24 - used;
    g->pending = 0;
    int fade = layer == 4 && alpha < 1.0f;
    if (fade) {
        if (g->strips.Fits(1)) {
            f32 a = 1.0f - alpha;
            GStrip* s = &g->strips.data[g->strips.count++];
            s->alpha = a;
            s->idx = idx;
        }
    }
    AddStripToCellItems(ctx, &idx);
}

void LoadGroundTexScales(GMat* g);
void DrawWorldMapAndOcean(GMat* g);
void fn_802B1BEC(void);

void DrawGMatLayers(GMat* g) {
    int c;
    GBlock* b;
    bool first;
    u32 m;
    int bit;
    int n;
    ValVec3* verts;
    InlineVec<GTex, 6>* texs;
    int i;
    int k;

    fn_802B1BEC();
    if (g->verts.Count() > 0) {
        LoadGroundTexScales(g);
        s32 old = SetFogEnabled(0);
        if (gDebugGroundLayerDraw) {
            BeginTexturedDrawWorld(g->worldmap);
        } else {
            BeginTexturedDrawWorld(GetSwlMapTexture());
        }
        BeginGroundMaterial(IsCrystalMode());
        for (i = 0; i < g->layers.Count(); i++) {
            texs = &g->layers.At(i)->texs;
            if (gDebugGroundLayerDraw) {
                SetGroundLayerTexture(g->layers.At(i)->detail, 1);
                SetGroundLayerTexture(GetWeightTexture(i), 2);
            } else {
                for (k = 0; k < texs->Count(); k++) {
                    SetGroundLayerTexture(texs->At(k)->tex, k + 1);
                }
                SetGroundLayerTexture(GetWeightTexture(i), 3);
            }
            verts = g->verts.At(0);
            n = g->verts.Count();
            bit = 1 << i;
            GList* lp = &g->lists[bit];
            for (m = bit; m < 65; lp++, m++) {
                if ((m & bit) && !lp->Empty()) {
                    first = ((bit - 1) & m) == 0;
                    for (b = lp->Head(); b; b = b->next) {
                        c = b->Count();
                        if (c > 0) {
                            DrawGroundLayer(verts, n, (u16*)b->At(0), c, first, i);
                        }
                    }
                }
            }
            if (gDebugGroundLayerDraw) {
                SetGroundLayerTexture(-1, 1);
                SetGroundLayerTexture(-1, 2);
            } else {
                for (k = 0; k < texs->Count(); k++) {
                    SetGroundLayerTexture(-1, k + 1);
                }
                SetGroundLayerTexture(-1, 3);
            }
        }
        EndGroundMaterial();
        EndTexturedDraw();
        SetFogEnabled(old);
        DrawPrio999Decals(g->verts.At(0), g->verts.Count());
        DrawWorldMapAndOcean(g);
        DrawTransparentObjects(g->verts.At(0), g->verts.Count());
    }
}

void DrawWorldMapAndOcean(GMat* g) {
    int stripIndex;
    s32 tex;
    int n;
    f32 scale;
    ValVec3* verts;
    GStrip* s;
    f32 x;
    int k;
    f32 y;
    f32 z;
    if (g->lists[0].head && g->worldmap != -2) {
        tex = g->worldmap;
        BVec m;
        m.z = 1.0f;
        m.x = 1.0f / (1024.0f * kWorldScale);
        m.y = 0.0f;
        ApplyBoneCmd(NewBoneVectorCmd(1, &m, 1));
        BeginTexturedDrawWorld(GetSwlMapTexture());
        BeginOceanMaterial(tex);
        verts = g->verts.data;
        n = g->verts.count;
        for (GBlock* b = g->lists[0].head; b; b = b->next) {
            DrawGroundFansAlpha(verts, n, (u16*)b->data, b->count);
        }
        for (stripIndex = 0, k = 0; stripIndex < g->strips.count; k += sizeof(GStrip), ++stripIndex) {
            s = (GStrip*)((u8*)g->strips.data + k);
            m.z = s->alpha;
            ApplyBoneCmd(NewBoneVectorCmd(1, &m, 1));
            DrawGroundFansAlpha(verts, n, s->idx, s->idx[0] + 1);
        }
        EndOceanMaterial();
        EndTexturedDraw();
    }
    if (g->crystal && g->oceanmap != -2) {
        tex = g->oceanmap;
        if (tex == g->worldmap) {
            scale = 1.0f / (1024.0f * kWorldScale);
        } else {
            scale = 8.0f / (1024.0f * kWorldScale);
        }
        BVec m;
        m.x = scale;
        m.y = 0.0f;
        m.z = 1.0f;
        ApplyBoneCmd(NewBoneVectorCmd(1, &m, 1));
        BeginTexturedDrawWorld(GetSwlMapTexture());
        BeginOceanMaterial(tex);
        const f32& nearRange = -2.0f + 1024.0f * kWorldScale / 2.0f;
        ValVec3* c = gOceanCorners;
        for (k = 0; k < 4; k++, c++) {
            f32 signX = (f32)((k & 1) ? -1 : 1);
            x = signX * nearRange;
            f32 signZ = (f32)((k & 2) ? -1 : 1);
            z = signZ * nearRange;
            y = GetHeightfieldHeight(0, x, z);
            c->x = x;
            c->y = y;
            c->z = z;
        }
        f32 far = 2048.0f * kWorldScale;
        c = &gOceanCorners[4];
        for (k = 4; k < 8; k++, c++) {
            z = (f32)((k & 1) ? -1 : 1) * far;
            x = (f32)((k & 2) ? -1 : 1) * far;
            y = GetHeightfieldHeight(0, z, x);
            c->x = z;
            c->y = y;
            c->z = x;
        }
        u16 idx[14] = {6, 0, 2, 6, 4, 5, 1, 6, 3, 1, 5, 7, 6, 2};
        DrawGroundFansAlpha(gOceanCorners, 8, idx, 14);
        EndOceanMaterial();
        EndTexturedDraw();
    }
    g->strips.count = 0;
}

}  // extern "C"

template <class T>
inline T* IdxBlock<T>::At(int i) {
    return &data[i];
}

template <class T>
inline int IdxBlock<T>::Count(void) {
    return count;
}

template <class T, int N>
inline int InlineVec<T, N>::Count(void) {
    return this->count;
}

template <class T, int N>
inline T* InlineVec<T, N>::At(int i) {
    return &this->data[i];
}

// Instantiate these accessors here so MWCC emits them at their retail link positions.
template int InlineVec<GLayer, 6>::Count(void);
template s16* IdxBlock<s16>::At(int i);
template int IdxBlock<s16>::Count(void);
GBlock* GList::Head(void) { return head; }
bool GList::Empty(void) { return head == 0; }
ValVec3* GVerts::At(int i) { return &data[i]; }
template int InlineVec<GTex, 6>::Count(void);
template GTex* InlineVec<GTex, 6>::At(int i);
template GLayer* InlineVec<GLayer, 6>::At(int i);

extern "C" {

void LoadGroundTexScales(GMat* g) {
    BVec v[2];
    InlineVec<GTex, 6>* texs = &g->layers.data->texs;
    BVec* p = v;
    for (int k = 0; k < texs->count; k++, p++) {
        p->x = texs->data[k].u;
        p->y = texs->data[k].v;
        p->z = 1.0f / 2048.0f;
    }
    ApplyBoneCmd(NewBoneVectorCmd(1, v, 2));
}

}  // extern "C"

int GVerts::Count(void) { return count; }

extern "C" {

void fn_802B1BEC(void) {}

void GetGMatVertex(GMat* g, ValVec3* out, int i) { *out = g->verts.data[i]; }

int GetLayerCount(GMat* g) { return g->layers.count; }

const char* GetGMatLayerName(GMat* g, int i) { return g->LayerName(i); }

s32 GetGMatLayerSurface(GMat* g, int i, int offroad) {
    if (i >= 0 && i < g->layers.count) {
        return g->layers.data[i].surface[offroad];
    }
    return 0;
}

}  // extern "C"
