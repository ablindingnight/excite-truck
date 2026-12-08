// Extra ground layers (0x802B8E50-0x802BB87C, "xlobj"): textured decals laid over the ground - the
// racing-line road strips built from the path sets, tree shadows and placed ground objects. Each decal
// is filed under its texture ("xlte" entries sorted by priority) and binned into the ground cells it
// touches at every grid level; per frame the ground builder hands each cell's triangle strips to the
// decals over it, which then draw them with their own texture matrix. Names are guesses apart from the
// strings.
#include "game/common.h"
#include "game/mathutil.h"
#include "game/faninfo.h"
#include "game/idealline.h"
#include "game/makeilpos.h"
#include "game/v2.h"
#include "game/vec3_init.h"
#include "game/math_types.h"
// Shadow grid scale (name unproven). A whole number, so MWCC keeps the load.
const f32 lbl_80564CB0 = 2;


extern "C" {
void* memset(void* dst, int c, size_t n);
int strcasecmp(const char* a, const char* b);
double sqrt(double x);
double fmod(double x, double y);
double cos(double x);
double sin(double x);
double ceil(double x);
int SafeSprintf(char* dst, int n, const char* fmt, ...);
void GamePanic(const char* fmt, ...);  // fatal
void DebugPrint(const char* fmt, ...);  // warning print
int GetMilliseconds(void);                   // milliseconds
int ResourceExists(const char* name);       // file exists
s32 LoadTextureByName(const char* name, int flags);
void gxForgetTexture(s32 tex);
ValueNode* GetUMatGlobalParams(void);
void RecordStatValue(const char* name, s32* value);
s32 fn_802B110C(s32 (*load)(const char*), const char* name);
FanCell* GetFanCell(s16 x, s16 y, int size);
extern "C++" f32 Floor(f32 x);  // weak (C++ linkage; this part of the file sits in an extern "C" block)
void ScaleVector2f(struct V2* r, const struct V2* a, f32 s);
void NormalizeVector(struct V2* v);
void fn_80144D64(Vec3* d, const Vec3* s);
const Vec3* GetLightDirection(void);
f32 fn_801DCF48(Vec3* n, f32 x, f32 z);  // ground height
}  // extern "C"
f32 Remap(float, float, float, float, float);
extern "C" {
void ShrinkStackBlock(void* p, s32 shrink);         // MemShrink
void SortArray(void* base, int num, int size, int (*cmp)(const void*, const void*));  // qsort
struct XSeg* FindExtensionByType(void* line, struct XSeg* prev);
#ifdef __MWERKS__
void fn_80136414(struct XSample* out, void* it, int idx);
#else
// PORT: idealline's fn_80136414 returns its 12-byte ILPos by value (the PPC passes the result slot first, as above;
// the i386 host ABI uses a hidden result pointer). Call the by-value function under its C name and copy.
struct PortILPos12 {
    u32 w[3];
};
PortILPos12 port_ro_fn_80136414(void* it, int idx) __asm__("_fn_80136414");
static inline void fn_80136414(struct XSample* out, void* it, int idx) {
    PortILPos12 r = port_ro_fn_80136414(it, idx);
    __builtin_memcpy(out, &r, sizeof(r));
}
#endif
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
s32 GetSwlMapTexture(void);
s32 GetRoadOpacityTexture(void);
void SetGroundLayerTexture(s32 tex, int stage);
void LoadTextureMatrix(int i, const f32 m[2][4]);
void fn_802DC130(void);
void fn_802DC134(void);
void fn_802DC278(void);
void fn_802DC27C(void);
void DrawXLObjectFans(void* verts, int nverts, const u16* idx, int n);
void DrawVertexStrip(void* verts, int nverts, const u16* idx, int n);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void operator delete(void* p);
void operator delete[](void* p);

class Vec2 : public V2 {
public:
    Vec2(void);  // out of line (empty, defined in another unit): retail calls it at each default construction
    Vec2(const V2& v) { *this = (const Vec2&)v; }
    Vec2& operator=(const Vec2& v);
    void SetXZ(const Vec3& v);
};

inline void AddScaled(V2* r, const V2* a, f32 s, const V2* b);
inline f32 Dot(const V2* a, const V2* b);

class XPathSet {
public:
    virtual void f8(void);
    virtual void* Get(int i);  // 0xC
};

extern "C" XPathSet* GetRacingLines(void);

struct XNode {
    f32 x;        // offset 0x0
    f32 y;        // offset 0x4
    f32 dx;       // offset 0x8
    f32 dz;       // offset 0xC
    u8 pad10[4];
    XNode* next;  // offset 0x14
    f32 len;      // offset 0x18
    f32 dist;     // offset 0x1C
};

struct XSample {
    void Pos(V2* out) {
        XNode* n = node;
        f32 u = t;
        out->x = Lerp(n->x, n->next->x, u);
        out->y = Lerp(n->y, n->next->y, u);
    }
    void Dir(V2* out) {
        XNode* n = node;
        f32 u = t;
        out->x = Lerp(n->dx, n->next->dx, u);
        out->y = Lerp(n->dz, n->next->dz, u);
    }
    XNode* node;  // offset 0x0
    f32 t;        // offset 0x4
    s32 seg;      // offset 0x8
};

struct XPoint {
    s16 x;    // offset 0x0
    s16 y;    // offset 0x2
    s32 idx;  // offset 0x4
};

struct XSeg {
    u8 pad0[8];
    s32 count;       // offset 0x8
    u8 padC[4];
    f32 width;       // offset 0x10
    XPoint pts[1];   // offset 0x14
};

#include "game/scopetimer.h"

#include "game/vecbase.h"

template <class T, int N>
struct InlineVec : VecBase<T> {
    InlineVec(void) : VecBase<T>(buf, N) {}
    T buf[N];  // offset 0xC
};

template <class T>
struct Arr : VecBase<T> {
    Arr(int n, const char* tag = "dsa_buf") : VecBase<T>(new (tag) T[n], n) { alloc = this->data; }
    ~Arr(void) { delete[] alloc; }
    void Shrink(void) {
        if (this->count < this->cap) {
            ShrinkStackBlock(alloc, (this->cap - this->count) * sizeof(T));
            this->cap = this->count;
        }
    }
    T* alloc;  // offset 0xC
};

template <class T>
void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

template <class T>
void SafeDeleteArray(T*& p) {
    if (p) {
        delete[] p;
        p = 0;
    }
}

// The road texture matrix: world x/z (2048 units) to texture u/v around the centre.
static inline void LoadRoadTexMtx(void) {
    f32 m[2][4] = {{1.0f / 2048, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 1.0f / 2048, 0.5f}};
    LoadTextureMatrix(2, m);
}

namespace {


template <class T>
struct Chunk : VecBase<T> {
    Chunk(void);
    ~Chunk(void);
    void Init(T* d, int n) {
        this->data = d;
        this->cap = n;
        this->count = 0;
    }
    void Reset(void) {
        this->count = 0;
        next = 0;
    }
    Chunk* next;  // offset 0xC
};

}  // namespace

// Not in the unnamed namespace: its "buffer_list[]" string has its own symbol in the original.
template <class T>
struct BufPool {
    BufPool(int n) : arr(n) {
        buf = new ("buffer_list[]") T[arr.cap * 4];
        for (int i = 0; i < arr.cap; i++) {
            arr.data[arr.count++].Init(buf + i * 4, 4);
        }
        arr.count = 0;
    }
    ~BufPool(void) { SafeDeleteArray(buf); }
    Chunk<T>* Alloc(void) {
        Chunk<T>* c = 0;
        if (arr.CanAdd()) {
            c = &arr.Next();
            c->Reset();
        }
        return c;
    }
    T* buf;                // offset 0x0
    Arr<Chunk<T> > arr;    // offset 0x4
};

namespace {

template <class T>
struct Cell {
    Cell(void);
    void Clear(void) { head = tail = 0; }
    T* Alloc(BufPool<T>* pool) {
        T* slot = 0;
        if (tail == 0 || !tail->CanAdd()) {
            Chunk<T>* c = pool->Alloc();
            if (c) {
                if (!head) {
                    head = c;
                }
                if (tail) {
                    tail->next = c;
                }
                tail = c;
                c->next = 0;
                slot = &tail->data[tail->count];
                tail->count++;
            }
        } else {
            slot = &tail->data[tail->count];
            tail->count++;
        }
        return slot;
    }
    Chunk<T>* head;  // offset 0x0
    Chunk<T>* tail;  // offset 0x4
};
template <> inline Cell<u16*>::Cell(void) { head = tail = 0; }

}  // namespace

struct Item : Cell<u16*> {
    Item(void) {
        type = 3;
        on = 1;
    }
    int Type(void);
    // The kind word through a getter: its value is a late temporary, not a named local (FillFanCellItems registers).
    u32 Kind(void) { return type; }  // name unproven
    struct Shadow* AsShadow(void);
    struct Obj* AsObj(void);
    // Helper unproven: retail has "road_inhibits_skags" as a weak string after Grid's, so it lives in an in-class
    // inline member of a global class; Item is the likeliest owner.
    int InhibitsSkags(void) { return GetUMatGlobalParams()->GetBool("road_inhibits_skags", 1); }
    u32 type;    // offset 0x8
    u8 on;       // offset 0xC
    Item* next;  // offset 0x10
};

template <> Chunk<u16*>::Chunk(void);
template <> Chunk<u16*>::~Chunk(void);
template <> Chunk<Item*>::Chunk(void);
template <> Chunk<Item*>::~Chunk(void);
template <> Cell<Item*>::Cell(void);

struct Shadow : Item {
    void GetBounds(V2* lo, V2* hi);
    V2 lo;           // offset 0x14
    V2 hi;           // offset 0x1C
    f32 mtx[2][4];   // offset 0x24
};

struct XScale {
    f32 u;     // offset 0x0
    f32 v;     // offset 0x4
    s32 prio;  // offset 0x8
};

struct Obj : Item {
    s16 X(void);
    s16 Y(void);
    void Init(int x, int y, XScale* s) {
        type = 2;
        this->x = x;
        this->y = y;
        scale = s;
    }
    void SetMtx(V2 p, V2 d) {
        f32 su = scale->u;
        f32 sv = scale->v;
        mtx[0][0] = d.y * su;
        mtx[0][1] = 0.0f;
        mtx[0][2] = -d.x * su;
        mtx[0][3] = 0.5f + su * (-p.x * d.y + p.y * d.x);
        mtx[1][0] = d.x * sv;
        mtx[1][1] = 0.0f;
        mtx[1][2] = d.y * sv;
        mtx[1][3] = v + sv * (-p.x * d.x - p.y * d.y);
    }
    s32 x;          // offset 0x14
    s32 y;          // offset 0x18
    V2 pos;         // offset 0x1C
    V2 dir;         // offset 0x24
    f32 v;          // offset 0x2C
    XScale* scale;  // offset 0x30
    f32 mtx[2][4];  // offset 0x34
};

extern "C" s32 fn_802B8E50(const char* name);

static inline s32 LoadTex(const char* name) { return *name ? fn_802B110C(fn_802B8E50, name) : -2; }

// FillA/FillB are (non-static) inlines defined before Grid: retail's weak strings come out in reverse creation
// order, FillA ("size", "rot"), FillB ("size"), then Grid's ctor ("tmp"), each function its own "size" (G9).
extern "C" {
void SetXLShadowFrame(Shadow* s, const V2* c, const V2* b, const V2* a);
void RotateV2By90(V2* v);
static inline const V2& PtV2(const ValPoint& p) { return *(const V2*)&p; }

void RotateVector2D(V2* v, f32 a);
f32 ConvertDegreesToRadians(f32 deg);
inline void FillA(Shadow* s, ValueNode* node, const ValMatrix* m) {
    Vec2 org;
    Vec2 along;
    Vec2 side;
    along.SetXZ(*(const Vec3*)&m->basis[2]);
    NormalizeVector(&along);
    side.SetXZ(*(const Vec3*)&m->basis[0]);
    NormalizeVector(&side);
    org.SetXZ(*(const Vec3*)&m->origin);
    Vec2 size = PtV2(node->GetPoint("size"));
    ScaleVector2f(&along, &along, size.y);
    ScaleVector2f(&side, &side, size.y);
    f32 k = -1.0f;
    f32 rot = ConvertDegreesToRadians(k * node->GetFloat("rot", 0.0f));
    RotateVector2D(&along, rot);
    RotateVector2D(&side, rot);
    AddScaled(&org, &org, -0.5f, &side);
    AddScaled(&org, &org, -0.5f, &along);
    SetXLShadowFrame(s, &side, &along, &org);
    s->type = 0;
}

inline void FillB(Shadow* s, ValueNode* node, const V2* pos, f32 scale) {
    Vec2 org;
    Vec2 along;
    Vec2 side;
    Vec2 size;
    ScaleVector2f(&size, &PtV2(node->GetPoint("size")), scale);
    Vec3 sun;
    fn_80144D64(&sun, GetLightDirection());
    Vec2 dir;
    dir.SetXZ(sun);
    NormalizeVector(&dir);
    ScaleVector2f(&along, &dir, size.y);
    ScaleVector2f(&side, &dir, size.x);
    RotateV2By90(&side);
    AddScaled(&org, pos, -0.5f, &side);
    Vec2 at;
    AddScaled(&at, pos, 0.5f, &along);
    Vec3Storage nrm;
    if (fn_801DCF48(&nrm, at.x, at.y)) {
        Vec2 n2;
        n2.SetXZ(nrm);
        f32 k = Remap(-0.6f, -0.1f, 0.4f, 1.0f, Dot(&n2, &dir));
        ScaleVector2f(&along, &along, k);
    }
    SetXLShadowFrame(s, &side, &along, &org);
    s->type = 1;
}
}  // extern "C"

struct Grid {
    // The cell count comes from the caller (its k/cnt are FillFanCellItems locals: numbering of the pool's this copy).
    Grid(s16 s, int cnt) {
        size = s;
        n = cnt;
        cells = new ("tmp") Cell<Item*>[cnt];
        pool = new ("tmpalloc") BufPool<Item*>(cnt * 6 / 4);
    }
    ~Grid(void) {
        delete pool;
        delete[] cells;
    }
    void Add(Item* it, int x, int y);
    void Put(Item* it, int x, int y) {
        int d;
        int s = size;
        d = s * 2;
        int cx = (x - s + 0x200) / d;
        int cy = (y - s + 0x200) / d;
        Cell<Item*>* c = &cells[cy * (0x400 / d) + cx];
        Item** slot = c->Alloc(pool);
        if (slot) {
            *slot = it;
        }
    }
    s16 size;               // offset 0x0
    Cell<Item*>* cells;     // offset 0x4
    s32 n;                  // offset 0x8
    BufPool<Item*>* pool;      // offset 0xC
};

// Defined after Grid, constructor above SetName: with this order the two pooled warning strings land where retail
// has them (constructor-path copy first, SetName's second).
struct TexEntry {
    TexEntry(const char* n, int p) {
        name = n;
        tex = LoadTex(n);
        if (tex == -2 && *n) {
            GamePanic("XLFanEmitter: Can't find texture %s", n);
        }
        head = 0;
        prio = p;
    }
    void SetName(const char* n) {
        tex = -2;
        tex = LoadTex(n);
        name = n;
        if (tex == -2 && *name) {
            GamePanic("XLFanEmitter: Can't find texture %s", name);
        }
    }
    const char* name;  // offset 0x0
    s32 tex;           // offset 0x4
    s32 prio;          // offset 0x8
    Item* head;        // offset 0xC
};


ModuleTag lbl_8055FA60;
u32 lbl_8055FA68 = MakeILPos(0xFFFF, 0);
s32 gXlObjTriangleCount;  // triangles drawn
s32 gXlObjFanCount;  // fans queued
BufPool<u16*>* gXlObjFanAllocator;
Arr<Obj>* gRoadObjects;
Arr<Shadow>* gTreeShadowList;
Arr<Item*>* lbl_8055FA80;
s32 lbl_8055FA84;
InlineVec<TexEntry*, 16> gXLTexEntries;
InlineVec<XScale, 4> lbl_804C004C;
TexEntry* gRacingLineTexEntries[4];

static inline TexEntry* FindTex(const char* name, int prio) {
    for (int i = 0; i < gXLTexEntries.Size(); i++) {
        TexEntry* e = gXLTexEntries.data[i];
        if (strcasecmp(e->name, name) == 0) {
            return e;
        }
    }
    TexEntry** d = gXLTexEntries.data + gXLTexEntries.count++;
    return *d = new ("xlte") TexEntry(name, prio);
}



extern "C" {

s32 fn_802B8E50(const char* name) {
    int ok = 0;
    if (name && ResourceExists(name)) {
        ok = 1;
    }
    if (ok) {
        return LoadTextureByName(name, 0);
    }
    return -2;
}

FanCell* GetFanChildCell(s16 x, s16 y, int size, int corner) {
    int h = size / 2;
    s16 cx = corner & 1 ? x + h : x - h;
    s16 cy = corner & 2 ? y + h : y - h;
    return GetFanCell(cx, cy, h);
}

TexEntry* GetRacingLineTexEntry(int slot, const XScale* sc) {
    if (!gRacingLineTexEntries[slot]) {
        const char* name = "";
        TexEntry* e = new ("xlte") TexEntry(name, sc->prio);
        gRacingLineTexEntries[slot] = e;
        gXLTexEntries.Next() = e;
    }
    return gRacingLineTexEntries[slot];
}

/* Helper unproven: retail creates the int-to-float bias constant BEFORE the literals of AddRoadScale, so a function with
   an int-to-float conversion was compiled here; nothing calls it and the linker strips it (global, not static: an
   unreferenced static is compiled late and its constant lands after the others). */
f32 ShadowCellSize(int n) { return (f32)n; }

XScale* AddRoadScale(int i) {
    XScale* e = &lbl_804C004C.data[lbl_804C004C.count++];
    e->prio = 0;
    e->v = 0.04857316f;
    ValueNode* root = GetUMatGlobalParams();
    char name[32];
    SafeSprintf(name, 0x20, "road%d", i + 1);
    ValueNode* n = root->FindChild(name);
    if (!n) {
        n = root->FindChild("road");
    }
    if (n) {
        e->v = n->GetFloat("tex_scale_v", e->v);
        e->prio = n->GetInt("prio", e->prio);
    }
    e->u = 0.5f;
    return e;
}

int fn_802B9100(FanCell* c) { return 0; }

inline f32 Ceil(f32 x);
inline s16 LowBit(s16 v);

static inline void BinShadows(Grid& g, TexEntry* te) {
    f32 h = g.size * lbl_80564CB0;
    f32 step = 2.0f * h;
    for (Item* it = te->head; it; it = it->next) {
        Vec2 lo, hi;
        it->AsShadow()->GetBounds(&lo, &hi);
        int x0 = (h + step * Floor(lo.x / step)) / lbl_80564CB0;
        int y0 = (h + step * Floor(lo.y / step)) / lbl_80564CB0;
        int x1 = (step * Ceil(hi.x / step) - h) / lbl_80564CB0;
        int y1 = (step * Ceil(hi.y / step) - h) / lbl_80564CB0;
        for (s16 x = x0; x <= (s16)x1; x += g.size * 2) {
            for (s16 y = y0; y <= (s16)y1; y += g.size * 2) {
                g.Add(it, x, y);
            }
        }
    }
}

// One level above BinShadows: its locals are created after the coarse-grid pass's (FillFanCellItems registers).
static inline void BinTex(Grid& g, TexEntry* te) { BinShadows(g, te); }  // name unproven

/* Helper name unproven: the coarse-grid pass over the neighbour cells; the boundary is needed (in place -1.00) */
static inline void FillCoarseGrid(s16 sz, Grid& g) {
    for (int x = sz - 0x200; x < 0x200; x += sz * 2) {
        int y = sz;
        for (y -= 0x200; y < 0x200; y += sz * 2) {
            InlineVec<Item*, 64> near;
            for (int k = 0; k < 4; k++) {
                for (Item** pp = GetFanChildCell(x, y, sz, k)->items; *pp; pp++) {
                    u32 t = (*pp)->Kind();
                    if (t <= 1) {
                        if (near.Find(*pp) == -1 && near.CanAdd()) {
                            if (t != 1 || g.size <= 4) {
                                near.Next() = *pp;
                            }
                        }
                    }
                }
            }
            for (int j = 0; j < near.count; j++) {
                g.Put(near.data[j], x, y);
            }
        }
    }
}

void FillFanCellItems(s16 size) {
    int d = size * 2;
    int k = 0x400 / d;
    int cnt = k * k;
    Grid g(size, cnt);
    for (int i = 0; i < gXLTexEntries.count; i++) {
        TexEntry* te;
        Obj* o;
        Item* it;
        te = gXLTexEntries.data[i];
        switch (te->head->Type()) {
        case 0:
        case 1:
            if (g.size == 4) {
                BinTex(g, te);
            }
            break;
        case 2:
            for (it = te->head; it; it = it->next) {
                o = it->AsObj();
                if (g.size == LowBit(o->X())) {
                    g.Add(it, o->X(), o->Y());
                }
            }
            break;
        }
    }
    s16 sz = g.size;
    if (sz > 4 && sz <= 8) {
        FillCoarseGrid(sz, g);
    }
    for (int x = size - 0x200; x < 0x200; x += d) {
        for (int y = size - 0x200; y < 0x200; y += d) {
            FanCell* cell = GetFanCell(x, y, size);
            int start = lbl_8055FA80->Size();
            int dd;
            int s = g.size;
            dd = s * 2;
            int row = (y - s + 0x200) / dd;
            for (Chunk<Item*>* c = g.cells[row * (0x400 / dd) + (x - s + 0x200) / dd].head; c;
                 c = c->next) {
                int cnt = c->count;
                for (int j = 0; j < cnt; j++) {
                    Item* it = c->data[j];
                    if (it->type == 2 && fn_802B9100(cell)) {
                        continue;
                    }
                    lbl_8055FA80->Next() = it;
                    int inhibit = 0;
                    if (it->type == 2 && it->InhibitsSkags()) {
                        inhibit = 1;
                    }
                    if (inhibit) {
                        cell->bits |= 0x800000;
                    }
                    if (it->type == 2) {
                        cell->bits |= 0x1000000;
                    }
                }
            }
            lbl_8055FA80->Next() = 0;
            cell->items = &lbl_8055FA80->data[start];
        }
    }
}

inline s16 Obj::Y(void) { return y; }

// DUMP_DATA lbl_802FAB60 s16
static const s16 lbl_802FAB60[32] = {
#include "dumpdata/lbl_802FAB60.inc"
};

inline s16 LowBit(s16 v) {
    v += 0x200;
    v %= 32;
    return lbl_802FAB60[v];
}

inline s16 Obj::X(void) { return x; }

inline Obj* Item::AsObj(void) { return (Obj*)this; }

inline void Grid::Add(Item* it, int x, int y) {
    int d;
    int s = size;
    d = s * 2;
    int cx = (x - s + 0x200) / d;
    int cy = (y - s + 0x200) / d;
    Cell<Item*>* c = &cells[cy * (0x400 / d) + cx];
    Item** slot = c->Alloc(pool);
    if (slot) {
        *slot = it;
    }
}

inline f32 Ceil(f32 x) { return ceil(x); }

inline void Shadow::GetBounds(V2* lo, V2* hi) {
    lo->x = this->lo.x;
    lo->y = this->lo.y;
    hi->x = this->hi.x;
    hi->y = this->hi.y;
}

inline Shadow* Item::AsShadow(void) { return (Shadow*)this; }

inline int Item::Type(void) { return type; }
template <> inline Chunk<Item*>::~Chunk(void) {}
template <> inline Chunk<Item*>::Chunk(void) {}
template <> inline Cell<Item*>::Cell(void) { head = tail = 0; }

int CompareTexEntryPrio(const void* a, const void* b) { return (*(TexEntry**)a)->prio - (*(TexEntry**)b)->prio; }

void InitXLObjects(void) {
    RecordStatValue("xlobj-tris", &gXlObjTriangleCount);
    RecordStatValue("xlobj-fans", &gXlObjFanCount);
    memset(gRacingLineTexEntries, 0, sizeof(gRacingLineTexEntries));
    gXlObjFanAllocator = new ("XLOFanAlloc") BufPool<u16*>(0x500);
    gTreeShadowList = 0;
    gRoadObjects = 0;
}
template <> inline Chunk<u16*>::~Chunk(void) {}
template <> inline Chunk<u16*>::Chunk(void) {}

static inline void FreeTexEntry(TexEntry* e) {
    if (e) {
        e->head = 0;
        if (e->tex != -2) {
            gxForgetTexture(e->tex);
        }
        delete e;
    }
}

void ShutdownXLObjects(void) {
    TexEntry* e;
    SafeDelete(gTreeShadowList);
    SafeDelete(gRoadObjects);
    for (int i = 0; i < gXLTexEntries.count; i++) {
        FreeTexEntry(gXLTexEntries.data[i]);
    }
    gXLTexEntries.count = 0;
    lbl_804C004C.count = 0;
    SafeDelete(lbl_8055FA80);
    memset(gRacingLineTexEntries, 0, sizeof(gRacingLineTexEntries));
    SafeDelete(gXlObjFanAllocator);
}

void fn_802BA004(void) { lbl_8055FA84 = 0; }


void AddRacingLine(void* line, int idx) {
    Obj* o;
    XPoint* pt;
    XSample smp;
    ScopeTimer timer("XLAddRacingLine");
    if (!line) {
        line = GetRacingLines()->Get(0);
    }
    LineFollower it;
    it.SetLine((CenterLine*)line);
    XScale* sc = AddRoadScale(idx);
    XSeg* s = FindExtensionByType(line, 0);
    if (s) {
        f32 w = s->width;
        sc->u = 1.0f / w;
        do {
            TexEntry* te = GetRacingLineTexEntry(idx, sc);
            if (te) {
                pt = s->pts;
                for (int k = 0; k < s->count; k++, pt++) {
                    fn_80136414(&smp, &it, pt->idx);
                    o = &gRoadObjects->data[gRoadObjects->count++];
                    o->Init(pt->x, pt->y, sc);
                    smp.Pos(&o->pos);
                    smp.Dir(&o->dir);
                    f32 inv = 1.0f / (f32)sqrt(o->dir.x * o->dir.x + o->dir.y * o->dir.y);
                    o->dir.x *= inv;
                    o->dir.y *= inv;
                    o->v = fmod(sc->v * (smp.node->dist + smp.node->len * smp.t), 1.0);
                    o->SetMtx(o->pos, o->dir);
                    o->next = te->head;
                    te->head = o;
                    lbl_8055FA84++;
                }
            }
            s = FindExtensionByType(line, s);
        } while (s);
    }
}

void XLAddRacingLines(void) {
    ScopeTimer timer("XLAddRacingLines");
    InlineVec<void*, 4> lines;
    void* first = GetRacingLines()->Get(0);
    void* l = first;
    int i = 0;
    while (lines.count + 1 <= lines.cap && i < 3) {
        if (l) {
            void*& slot = lines.data[lines.count++];
            slot = l;
        }
        i++;
        l = GetRacingLines()->Get(i);
        if (l == first || !l) {
            break;
        }
    }
    int total = 0;
    for (int j = 0; j < lines.count; j++) {
        void* ln = lines.data[j];
        XSeg* s = FindExtensionByType(ln, 0);
        if (s) {
            do {
                total += s->count;
                s = FindExtensionByType(ln, s);
            } while (s);
        }
    }
    gRoadObjects = new ("roadobject[]") Arr<Obj>(total, "roadobject[]");
    for (int j = 0; j < lines.count; j++) {
        AddRacingLine(lines.data[j], j);
    }
}

void SetXLShadowFrame(Shadow* s, const V2* c, const V2* b, const V2* a);
void RotateV2By90(V2* v);


Shadow* AddTreeShadow(ValueNode* node, const V2* pos, f32 scale) {
    Shadow* s = &gTreeShadowList->data[gTreeShadowList->count++];
    FillB(s, node, pos, scale);
    const char* tex = node->GetValue("texture");
    TexEntry* te = FindTex(tex, 999);
    s->next = te->head;
    te->head = s;
    lbl_8055FA84++;
    return s;
}

/* Helper name unproven; parameter order unproven */
static inline f32 Dot4_hm(f32 ay, f32 ax, f32 by, f32 bx) { return ax * bx + ay * by; }
// Complete inverse-basis shadow matrix output; helper name unproven.
static inline void SetShadowMatrix(Shadow* s, const V2* c, const V2* b, const V2* a) {
    /* store-then-readback unproven (needed for retail's 0.0 birth) */
    s->mtx[0][0] = c->x * b->y;
    s->mtx[0][1] = 0.0f;
    f32 det = s->mtx[0][0] - b->x * c->y;
    f32 i00 = b->y / det;
    f32 i01 = -b->x / det;
    f32 i10 = -c->y / det;
    f32 i11 = c->x / det;
    s->mtx[0][0] = i00;
    s->mtx[0][2] = i01;
    s->mtx[0][3] = -(Dot4_hm(a->y, a->x, i01, i00));
    s->mtx[1][0] = i10;
    s->mtx[1][1] = 0.0f;
    s->mtx[1][2] = i11;
    s->mtx[1][3] = -(a->y * i11 + a->x * i10);
    s->mtx[1][0] *= -1.0f;
    s->mtx[1][1] *= -1.0f;
    s->mtx[1][2] *= -1.0f;
    s->mtx[1][3] *= -1.0f;
    s->mtx[1][3] += 1.0f;
}

// Bounds of the shadow quad; helper name unproven.
static inline void SetShadowBounds(Shadow* s, const V2* c, const V2* b, const V2* a) {
    s->lo.x = MinF(a->x, MinF(a->x + c->x, MinF(a->x + b->x, b->x + (a->x + c->x))));
    s->lo.y = MinF(a->y, MinF(a->y + c->y, MinF(a->y + b->y, b->y + (a->y + c->y))));
    s->hi.x = MaxF(a->x, MaxF(a->x + c->x, MaxF(a->x + b->x, b->x + (a->x + c->x))));
    s->hi.y = MaxF(a->y, MaxF(a->y + c->y, MaxF(a->y + b->y, b->y + (a->y + c->y))));
}

void SetXLShadowFrame(Shadow* s, const V2* c, const V2* b, const V2* a) {
    SetShadowMatrix(s, c, b, a);
    SetShadowBounds(s, c, b, a);
}

void RotateV2By90(V2* v) {
    f32 x = v->x;
    v->x = v->y;
    v->y = -x;
}

void RotateVector2D(V2* v, f32 a);
f32 ConvertDegreesToRadians(f32 deg);


Shadow* CreateShadowEntry(ValueNode* node, const ValMatrix* m) {
    Shadow* s = &gTreeShadowList->data[gTreeShadowList->count++];
    FillA(s, node, m);
    const char* tex = node->GetValue("texture");
    TexEntry* te = FindTex(tex, node->GetInt("prio", 888));
    s->next = te->head;
    te->head = s;
    lbl_8055FA84++;
    return s;
}

static inline f32 CosF(f32 v) { return (f32)cos(v); }

void RotateVector2D(V2* v, f32 a) {
    f32 x = v->x;
    f32 c = CosF(a);
    f32 s = sin(a);
    v->x = v->x * c - v->y * s;
    v->y = x * s + v->y * c;
}

f32 ConvertDegreesToRadians(f32 deg) { return 0.017453292f * deg; }

void AllocTreeShadowList(int n) { gTreeShadowList = new ("treeshdwlst") Arr<Shadow>(n, "treeshdwlst"); }

void XLEndAddObjects(void) {
    ScopeTimer timer("XLEndAddObjects");
    int total = 0;
    for (s16 sz = 4; sz <= 0x40; sz *= 2) {
        int k = 0x400 / (sz * 2);
        total += k * k * 5;
    }
    lbl_8055FA80 = new ("gpobject") Arr<Item*>(total);
    for (s16 sz = 4; sz <= 0x40; sz *= 2) {
        FillFanCellItems(sz);
    }
    lbl_8055FA80->Shrink();
    SortArray(gXLTexEntries.data, gXLTexEntries.count, 4, CompareTexEntryPrio);
}

void SetXLItemOn(Item* it, u8 on) { it->on = on; }

void ResetXLStrips(void) {
    gXlObjTriangleCount = 0;
    gXlObjFanCount = 0;
    for (int i = 0; i < gXLTexEntries.count; i++) {
        for (Item* it = gXLTexEntries.data[i]->head; it; it = it->next) {
        }
    }
    gXlObjFanAllocator->arr.count = 0;
}

void AddStripToCellItems(FanCell* cell, u16** strip) {
    for (Item** pp = cell->items; *pp; pp++) {
        u16** slot = (*pp)->Alloc(gXlObjFanAllocator);
        if (slot) {
            *slot = *strip;
            gXlObjFanCount++;
        }
    }
}

static inline int Tris(int n) { return n < 0 ? 0 : n; }

// Add the clamped triangle count for a strip after drawing it.
static inline void AddStripTriangles(int count) {
    const int triangles = Tris(count);
    const int total = gXlObjTriangleCount;
    // The explicit assignment keeps the retail operand order in the following add.
    gXlObjTriangleCount = total;
    gXlObjTriangleCount += triangles;
}

/* Helper name unproven: draws every strip of a list of items. */
static inline void DrawEntryStrips(Item* it, void* verts, int nverts) {
    u16*st;
    int j;
    for (; it; it = it->next) {
        if (!it->head) {
            continue;
        }
        LoadTextureMatrix(0, ((Obj*)it)->mtx);
        Chunk<u16*>* c = it->head;
        do {
            for (j = 0; j < c->count; j++) {
                u16** d = c->data;
                st = d[j];
                DrawVertexStrip(verts, nverts, st, st[0] + 1);
                AddStripTriangles(d[j][0] - 1);
            }
            c = c->next;
        } while (c);
        it->Clear();
    }
}

void DrawPrio999Decals(void* verts, int nverts) {
    u16 **d;
    Chunk<u16*> *c;
    Item* head;
    int i;
    TexEntry* te;
    u16* st;
    int j;
    for (i = 0; i < gXLTexEntries.count; i++) {
        te = gXLTexEntries.data[i];
        if (te->prio != 999) {
            continue;
        }
        head = te->head;
        if (!head) {
            continue;
        }
        if (te->tex != -2) {
            switch (head->type) {
            case 0:
            case 1:
                BeginTexturedDrawWorld(te->tex);
                fn_802DC130();
                for (Item* it = te->head; it; it = it->next) {

                    if (!it->head) {
                        continue;
                    }
                    if (it->on) {
                        LoadTextureMatrix(0, ((Shadow*)it)->mtx);
                        c = it->head;
                        do {
                            for (j = 0; j < c->count; j++) {
                                d = c->data;
                                st = d[j];
                                DrawXLObjectFans(verts, nverts, st, st[0] + 1);
                                AddStripTriangles(d[j][0] - 1);
                            }
                            c = c->next;
                        } while (c);
                    }
                    it->Clear();
                }
                fn_802DC134();
                EndTexturedDraw();
                break;
            case 2: {

                BeginTexturedDrawWorld(GetSwlMapTexture());
                fn_802DC278();
                SetGroundLayerTexture(te->tex, 1);
                SetGroundLayerTexture(GetRoadOpacityTexture(), 2);
                LoadRoadTexMtx();
                DrawEntryStrips(te->head, verts, nverts);
                SetGroundLayerTexture(-1, 1);
                SetGroundLayerTexture(-1, 2);
                fn_802DC27C();
                EndTexturedDraw();
                break;
            }
            }
        } else {
            for (Item* it = head; it; it = it->next) {
                it->Clear();
            }
        }
    }
}

void DrawTransparentObjects(void* verts, int nverts) {
    Item* head;
    Chunk<u16*> *c;
    u16* st;
    int i;
    int j;
    u16 **d;
    Item* it;
    TexEntry* te;
    for (i = 0; i < gXLTexEntries.count; i++) {
        te = gXLTexEntries.data[i];
        if (te->prio == 999) {
            continue;
        }
        head = te->head;
        if (!head) {
            continue;
        }
        if (te->tex != -2) {
            switch (head->type) {

            case 0:
            case 1:
                BeginTexturedDrawWorld(te->tex);
                fn_802DC130();
                for (it = te->head; it; it = it->next) {
                    if (!it->head) {
                        continue;
                    }
                    if (it->on) {
                        LoadTextureMatrix(0, ((Shadow*)it)->mtx);
                        c = it->head;
                        do {
                            for (j = 0; j < c->count; j++) {
                                d = c->data;
                                st = d[j];
                                DrawXLObjectFans(verts, nverts, st, st[0] + 1);
                                AddStripTriangles(d[j][0] - 1);
                            }
                            c = c->next;
                        } while (c);
                    }
                    it->Clear();
                }
                fn_802DC134();
                EndTexturedDraw();
                break;
            case 2: {

                BeginTexturedDrawWorld(GetSwlMapTexture());
                fn_802DC278();
                SetGroundLayerTexture(te->tex, 1);
                SetGroundLayerTexture(GetRoadOpacityTexture(), 2);
                LoadRoadTexMtx();
                DrawEntryStrips(te->head, verts, nverts);
                SetGroundLayerTexture(-1, 1);
                SetGroundLayerTexture(-1, 2);
                fn_802DC27C();
                EndTexturedDraw();
                break;
            }
            }
        } else {
            for (Item* it = head; it; it = it->next) {
                it->Clear();
            }
        }
    }
}

void SetDecalTextureName(const char* name, int slot) {
    TexEntry* te = gRacingLineTexEntries[slot];
    if (te && strcasecmp(te->name, name) != 0) {
        if (te->tex != -2) {
            gxForgetTexture(te->tex);
        }
        te->SetName(name);
    }
}

}  // extern "C"


namespace {


}  // namespace

// Vec2's member-wise assignment, defined after its uses, so this unit calls the out-of-line weak copy (retail's kept
// copy is aiobst's).
inline Vec2& Vec2::operator=(const Vec2& v) {
    *(V2*)this = v;  // the base struct's word copy
    return *this;
}
