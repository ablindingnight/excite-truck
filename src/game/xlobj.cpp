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
#include "game/v2.h"
#include "game/vec3_init.h"
#include "game/math_types.h"
// Shadow grid scale (name unproven): a named constant with external linkage defined before any code, retail's first
// .sdata2 entry. BinShadows takes it by const reference, so its value is not folded into the divisions there.
extern const f32 lbl_80564CB0;
const f32 lbl_80564CB0 = 2.0f;


extern "C" {
void* memset(void* dst, int c, size_t n);
int strcasecmp(const char* a, const char* b);
double sqrt(double x);
double fmod(double x, double y);
double cos(double x);
double sin(double x);
double ceil(double x);
int fn_801345D8(char* dst, int n, const char* fmt, ...);
void fn_802E317C(const char* fmt, ...);  // fatal
void fn_802E30C8(const char* fmt, ...);  // warning print
int fn_802E2C20(void);                   // milliseconds
int fn_8012C33C(const char* name);       // file exists
s32 fn_802CAC28(const char* name, int flags);
void gxForgetTexture(s32 tex);
ValueNode* fn_802B59CC(void);
void RecordStatValue(const char* name, s32* value);
s32 fn_802B110C(s32 (*load)(const char*), const char* name);
FanCell* fn_802BE844(s16 x, s16 y, int size);
extern "C++" f32 Floor(f32 x);  // weak (C++ linkage; this part of the file sits in an extern "C" block)
// Vec2's empty constructor, which retail calls out of line here, by its mangled name: declaring it out of line in
// the class would add calls at every other default-constructed Vec2.
void __ct__4Vec2Fv(class Vec2* v);
void ScaleVector2f(struct V2* r, const struct V2* a, f32 s);
void NormalizeVector(struct V2* v);
void fn_80144D64(Vec3* d, const Vec3* s);
const Vec3* fn_802C9A40(void);
f32 fn_801DCF48(Vec3* n, f32 x, f32 z);  // ground height
}  // extern "C"
f32 Remap(float, float, float, float, float);
extern "C" {
void fn_801286A0(void* p, s32 shrink);         // MemShrink
void fn_80265DCC(void* base, int num, int size, int (*cmp)(const void*, const void*));  // qsort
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
void fn_802C8BD0(s32 tex);
void fn_802C8D74(void);
s32 fn_802C28C0(void);
s32 fn_802C21B8(void);
void fn_802CADD0(s32 tex, int stage);
void fn_802D3D94(int i, const f32 m[2][4]);
void fn_802DC130(void);
void fn_802DC134(void);
void fn_802DC278(void);
void fn_802DC27C(void);
void fn_802DC138(void* verts, int nverts, const u16* idx, int n);
void DrawVertexStrip(void* verts, int nverts, const u16* idx, int n);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void operator delete(void* p);
void operator delete[](void* p);

class Vec2 : public V2 {
public:
    Vec2(void) {}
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

extern "C" XPathSet* fn_80156A40(void);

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
        out->x = LerpT(u, n->x, n->next->x);
        out->y = LerpT(u, n->y, n->next->y);
    }
    void Dir(V2* out) {
        XNode* n = node;
        f32 u = t;
        out->x = LerpT(u, n->dx, n->next->dx);
        out->y = LerpT(u, n->dz, n->next->dz);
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
            fn_801286A0(alloc, (this->cap - this->count) * sizeof(T));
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
    fn_802D3D94(2, m);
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
    // The kind word through a getter: its value is a late temporary, not a named local (fn_802B9108 registers).
    u32 Kind(void) { return type; }  // name unproven
    struct Shadow* AsShadow(void);
    struct Obj* AsObj(void);
    // Helper unproven: retail has "road_inhibits_skags" as a weak string after Grid's, so it lives in an in-class
    // inline member of a global class; Item is the likeliest owner.
    int InhibitsSkags(void) { return fn_802B59CC()->GetBool("road_inhibits_skags", 1); }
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
void fn_802BA848(Shadow* s, const V2* c, const V2* b, const V2* a);
void fn_802BAA50(V2* v);
static inline const V2& PtV2(const ValPoint& p) { return *(const V2*)&p; }

void RotateVector2D(V2* v, f32 a);
f32 ConvertDegreesToRadians(f32 deg);
inline void FillA(Shadow* s, ValueNode* node, const ValMatrix* m) {
    Vec2 org;
    __ct__4Vec2Fv(&org);
    Vec2 along;
    __ct__4Vec2Fv(&along);
    Vec2 side;
    __ct__4Vec2Fv(&side);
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
    fn_802BA848(s, &side, &along, &org);
    s->type = 0;
}

inline void FillB(Shadow* s, ValueNode* node, const V2* pos, f32 scale) {
    Vec2 org;
    __ct__4Vec2Fv(&org);
    Vec2 along;
    __ct__4Vec2Fv(&along);
    Vec2 side;
    __ct__4Vec2Fv(&side);
    Vec2 size;
    __ct__4Vec2Fv(&size);
    ScaleVector2f(&size, &PtV2(node->GetPoint("size")), scale);
    Vec3 sun;
    fn_80144D64(&sun, fn_802C9A40());
    Vec2 dir;
    __ct__4Vec2Fv(&dir);
    dir.SetXZ(sun);
    NormalizeVector(&dir);
    ScaleVector2f(&along, &dir, size.y);
    ScaleVector2f(&side, &dir, size.x);
    fn_802BAA50(&side);
    AddScaled(&org, pos, -0.5f, &side);
    Vec2 at;
    __ct__4Vec2Fv(&at);
    AddScaled(&at, pos, 0.5f, &along);
    Vec3 nrm;
    DefaultConstructVec3(&nrm);
    if (fn_801DCF48(&nrm, at.x, at.y)) {
        Vec2 n2;
        __ct__4Vec2Fv(&n2);
        n2.SetXZ(nrm);
        f32 k = Remap(-0.6f, -0.1f, 0.4f, 1.0f, Dot(&n2, &dir));
        ScaleVector2f(&along, &along, k);
    }
    fn_802BA848(s, &side, &along, &org);
    s->type = 1;
}
}  // extern "C"

struct Grid {
    // The cell count comes from the caller (its k/cnt are fn_802B9108 locals: numbering of the pool's this copy).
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
            fn_802E317C("XLFanEmitter: Can't find texture %s", n);
        }
        head = 0;
        prio = p;
    }
    void SetName(const char* n) {
        tex = -2;
        tex = LoadTex(n);
        name = n;
        if (tex == -2 && *name) {
            fn_802E317C("XLFanEmitter: Can't find texture %s", name);
        }
    }
    const char* name;  // offset 0x0
    s32 tex;           // offset 0x4
    s32 prio;          // offset 0x8
    Item* head;        // offset 0xC
};


ModuleTag lbl_8055FA60;
static inline u32 XLWord(u32 v) { return v; }
u32 lbl_8055FA68 = XLWord(0xFFFF0000);
s32 lbl_8055FA6C;  // triangles drawn
s32 lbl_8055FA70;  // fans queued
BufPool<u16*>* lbl_8055FA74;
Arr<Obj>* lbl_8055FA78;
Arr<Shadow>* lbl_8055FA7C;
Arr<Item*>* lbl_8055FA80;
s32 lbl_8055FA84;
InlineVec<TexEntry*, 16> lbl_804BFFF4;
InlineVec<XScale, 4> lbl_804C004C;
TexEntry* lbl_804C0088[4];

static inline TexEntry* FindTex(const char* name, int prio) {
    for (int i = 0; i < lbl_804BFFF4.Size(); i++) {
        TexEntry* e = lbl_804BFFF4.data[i];
        if (strcasecmp(e->name, name) == 0) {
            return e;
        }
    }
    TexEntry** d = lbl_804BFFF4.data + lbl_804BFFF4.count++;
    return *d = new ("xlte") TexEntry(name, prio);
}



extern "C" {

s32 fn_802B8E50(const char* name) {
    int ok = 0;
    if (name && fn_8012C33C(name)) {
        ok = 1;
    }
    if (ok) {
        return fn_802CAC28(name, 0);
    }
    return -2;
}

FanCell* fn_802B8EB8(s16 x, s16 y, int size, int corner) {
    int h = size / 2;
    s16 cx = corner & 1 ? x + h : x - h;
    s16 cy = corner & 2 ? y + h : y - h;
    return fn_802BE844(cx, cy, h);
}

TexEntry* fn_802B8EF0(int slot, const XScale* sc) {
    if (!lbl_804C0088[slot]) {
        const char* name = "";
        TexEntry* e = new ("xlte") TexEntry(name, sc->prio);
        lbl_804C0088[slot] = e;
        lbl_804BFFF4.Next() = e;
    }
    return lbl_804C0088[slot];
}

/* Helper unproven: retail creates the int-to-float bias constant BEFORE the literals of fn_802B8FE0, so a function with
   an int-to-float conversion was compiled here; nothing calls it and the linker strips it (global, not static: an
   unreferenced static is compiled late and its constant lands after the others). */
f32 ShadowCellSize(int n) { return (f32)n; }

XScale* fn_802B8FE0(int i) {
    XScale* e = &lbl_804C004C.data[lbl_804C004C.count++];
    e->prio = 0;
    e->v = 0.04857316f;
    ValueNode* root = fn_802B59CC();
    char name[32];
    fn_801345D8(name, 0x20, "road%d", i + 1);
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

static inline void BinShadows(Grid& g, TexEntry* te, const f32& s) {
    f32 h = g.size * s;
    f32 step = 2.0f * h;
    for (Item* it = te->head; it; it = it->next) {
        Vec2 lo, hi;
        __ct__4Vec2Fv(&lo);
        __ct__4Vec2Fv(&hi);
        it->AsShadow()->GetBounds(&lo, &hi);
        int x0 = (h + step * Floor(lo.x / step)) / s;
        int y0 = (h + step * Floor(lo.y / step)) / s;
        int x1 = (step * Ceil(hi.x / step) - h) / s;
        int y1 = (step * Ceil(hi.y / step) - h) / s;
        for (s16 x = x0; x <= (s16)x1; x += g.size * 2) {
            for (s16 y = y0; y <= (s16)y1; y += g.size * 2) {
                g.Add(it, x, y);
            }
        }
    }
}

// One level above BinShadows: its locals are created after the coarse-grid pass's (fn_802B9108 registers).
static inline void BinTex(Grid& g, TexEntry* te) { BinShadows(g, te, lbl_80564CB0); }  // name unproven

/* Helper name unproven: the coarse-grid pass over the neighbour cells; the boundary is needed (in place -1.00) */
static inline void FillCoarseGrid(s16 sz, Grid& g) {
    for (int x = sz - 0x200; x < 0x200; x += sz * 2) {
        int y = sz;
        for (y -= 0x200; y < 0x200; y += sz * 2) {
            InlineVec<Item*, 64> near;
            for (int k = 0; k < 4; k++) {
                for (Item** pp = fn_802B8EB8(x, y, sz, k)->items; *pp; pp++) {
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

/* Helper name unproven */
static inline int GroundItemCount(void) {
    return lbl_8055FA80->count;
}

void fn_802B9108(s16 size) {
    int d = size * 2;
    int k = 0x400 / d;
    int cnt = k * k;
    Grid g(size, cnt);
    for (int i = 0; i < lbl_804BFFF4.count; i++) {
        TexEntry* te;
        Obj* o;
        Item* it;
        te = lbl_804BFFF4.data[i];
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
        int start;
        for (int y = size - 0x200; y < 0x200; y += d) {
            FanCell* cell = fn_802BE844(x, y, size);
            start = GroundItemCount();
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

int fn_802B9B50(const void* a, const void* b) { return (*(TexEntry**)a)->prio - (*(TexEntry**)b)->prio; }

void fn_802B9B68(void) {
    RecordStatValue("xlobj-tris", &lbl_8055FA6C);
    RecordStatValue("xlobj-fans", &lbl_8055FA70);
    memset(lbl_804C0088, 0, sizeof(lbl_804C0088));
    lbl_8055FA74 = new ("XLOFanAlloc") BufPool<u16*>(0x500);
    lbl_8055FA7C = 0;
    lbl_8055FA78 = 0;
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

void fn_802B9D08(void) {
    TexEntry* e;
    SafeDelete(lbl_8055FA7C);
    SafeDelete(lbl_8055FA78);
    for (int i = 0; i < lbl_804BFFF4.count; i++) {
        FreeTexEntry(lbl_804BFFF4.data[i]);
    }
    lbl_804BFFF4.count = 0;
    lbl_804C004C.count = 0;
    SafeDelete(lbl_8055FA80);
    memset(lbl_804C0088, 0, sizeof(lbl_804C0088));
    SafeDelete(lbl_8055FA74);
}

void fn_802BA004(void) { lbl_8055FA84 = 0; }


void AddRacingLine(void* line, int idx) {
    Obj* o;
    XPoint* pt;
    XSample smp;
    ScopeTimer timer("XLAddRacingLine");
    if (!line) {
        line = fn_80156A40()->Get(0);
    }
    LineFollower it;
    it.SetLine((CenterLine*)line);
    XScale* sc = fn_802B8FE0(idx);
    XSeg* s = FindExtensionByType(line, 0);
    if (s) {
        f32 w = s->width;
        sc->u = 1.0f / w;
        do {
            TexEntry* te = fn_802B8EF0(idx, sc);
            if (te) {
                pt = s->pts;
                for (int k = 0; k < s->count; k++, pt++) {
                    fn_80136414(&smp, &it, pt->idx);
                    o = &lbl_8055FA78->data[lbl_8055FA78->count++];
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

void fn_802BA348(void) {
    ScopeTimer timer("XLAddRacingLines");
    InlineVec<void*, 4> lines;
    void* first = fn_80156A40()->Get(0);
    void* l = first;
    int i = 0;
    while (lines.count + 1 <= lines.cap && i < 3) {
        if (l) {
            void*& slot = lines.data[lines.count++];
            slot = l;
        }
        i++;
        l = fn_80156A40()->Get(i);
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
    lbl_8055FA78 = new ("roadobject[]") Arr<Obj>(total, "roadobject[]");
    for (int j = 0; j < lines.count; j++) {
        AddRacingLine(lines.data[j], j);
    }
}

void fn_802BA848(Shadow* s, const V2* c, const V2* b, const V2* a);
void fn_802BAA50(V2* v);


Shadow* fn_802BA580(ValueNode* node, const V2* pos, f32 scale) {
    Shadow* s = &lbl_8055FA7C->data[lbl_8055FA7C->count++];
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

void fn_802BA848(Shadow* s, const V2* c, const V2* b, const V2* a) {
    SetShadowMatrix(s, c, b, a);
    SetShadowBounds(s, c, b, a);
}

void fn_802BAA50(V2* v) {
    f32 x = v->x;
    v->x = v->y;
    v->y = -x;
}

void RotateVector2D(V2* v, f32 a);
f32 ConvertDegreesToRadians(f32 deg);


Shadow* CreateShadowEntry(ValueNode* node, const ValMatrix* m) {
    Shadow* s = &lbl_8055FA7C->data[lbl_8055FA7C->count++];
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

void fn_802BAD9C(int n) { lbl_8055FA7C = new ("treeshdwlst") Arr<Shadow>(n, "treeshdwlst"); }

void fn_802BAE50(void) {
    ScopeTimer timer("XLEndAddObjects");
    int total = 0;
    for (s16 sz = 4; sz <= 0x40; sz *= 2) {
        int k = 0x400 / (sz * 2);
        total += k * k * 5;
    }
    lbl_8055FA80 = new ("gpobject") Arr<Item*>(total);
    for (s16 sz = 4; sz <= 0x40; sz *= 2) {
        fn_802B9108(sz);
    }
    lbl_8055FA80->Shrink();
    fn_80265DCC(lbl_804BFFF4.data, lbl_804BFFF4.count, 4, fn_802B9B50);
}

void fn_802BAF98(Item* it, u8 on) { it->on = on; }

void fn_802BAFA0(void) {
    lbl_8055FA6C = 0;
    lbl_8055FA70 = 0;
    for (int i = 0; i < lbl_804BFFF4.count; i++) {
        for (Item* it = lbl_804BFFF4.data[i]->head; it; it = it->next) {
        }
    }
    lbl_8055FA74->arr.count = 0;
}

void fn_802BAFF8(FanCell* cell, u16** strip) {
    for (Item** pp = cell->items; *pp; pp++) {
        u16** slot = (*pp)->Alloc(lbl_8055FA74);
        if (slot) {
            *slot = *strip;
            lbl_8055FA70++;
        }
    }
}

static inline int Tris(int n) { return n < 0 ? 0 : n; }

// Add the clamped triangle count for a strip after drawing it.
static inline void AddStripTriangles(int count) {
    const int triangles = Tris(count);
    const int total = lbl_8055FA6C;
    // The explicit assignment keeps the retail operand order in the following add.
    lbl_8055FA6C = total;
    lbl_8055FA6C += triangles;
}

/* Helper name unproven: draws every item strip of one texture entry. */
static inline Item* DrawEntryStrips(Item* it, TexEntry* te, void* verts, int nverts) {
    u16*st;
    int j;
    for (it = te->head; it; it = it->next) {
        if (!it->head) {
            continue;
        }
        fn_802D3D94(0, ((Obj*)it)->mtx);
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
    return it;
}

void fn_802BB0FC(void* verts, int nverts) {
    u16 **d;
    Chunk<u16*> *c;
    Item* head;
    Item* it;
    int i;
    TexEntry* te;
    u16* st;
    int j;
    for (i = 0; i < lbl_804BFFF4.count; i++) {
        te = lbl_804BFFF4.data[i];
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
                fn_802C8BD0(te->tex);
                fn_802DC130();
                for (Item* it = te->head; it; it = it->next) {

                    if (!it->head) {
                        continue;
                    }
                    if (it->on) {
                        fn_802D3D94(0, ((Shadow*)it)->mtx);
                        c = it->head;
                        do {
                            for (j = 0; j < c->count; j++) {
                                d = c->data;
                                st = d[j];
                                fn_802DC138(verts, nverts, st, st[0] + 1);
                                AddStripTriangles(d[j][0] - 1);
                            }
                            c = c->next;
                        } while (c);
                    }
                    it->Clear();
                }
                fn_802DC134();
                fn_802C8D74();
                break;
            case 2: {

                fn_802C8BD0(fn_802C28C0());
                fn_802DC278();
                fn_802CADD0(te->tex, 1);
                fn_802CADD0(fn_802C21B8(), 2);
                LoadRoadTexMtx();
                it = DrawEntryStrips(it, te, verts, nverts);
                fn_802CADD0(-1, 1);
                fn_802CADD0(-1, 2);
                fn_802DC27C();
                fn_802C8D74();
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
    for (i = 0; i < lbl_804BFFF4.count; i++) {
        te = lbl_804BFFF4.data[i];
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
                fn_802C8BD0(te->tex);
                fn_802DC130();
                for (it = te->head; it; it = it->next) {
                    if (!it->head) {
                        continue;
                    }
                    if (it->on) {
                        fn_802D3D94(0, ((Shadow*)it)->mtx);
                        c = it->head;
                        do {
                            for (j = 0; j < c->count; j++) {
                                d = c->data;
                                st = d[j];
                                fn_802DC138(verts, nverts, st, st[0] + 1);
                                AddStripTriangles(d[j][0] - 1);
                            }
                            c = c->next;
                        } while (c);
                    }
                    it->Clear();
                }
                fn_802DC134();
                fn_802C8D74();
                break;
            case 2: {

                fn_802C8BD0(fn_802C28C0());
                fn_802DC278();
                fn_802CADD0(te->tex, 1);
                fn_802CADD0(fn_802C21B8(), 2);
                LoadRoadTexMtx();
                it = DrawEntryStrips(it, te, verts, nverts);
                fn_802CADD0(-1, 1);
                fn_802CADD0(-1, 2);
                fn_802DC27C();
                fn_802C8D74();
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

void fn_802BB674(const char* name, int slot) {
    TexEntry* te = lbl_804C0088[slot];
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
