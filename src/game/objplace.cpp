// Ground object placement (0x802B1D38-0x802B3FC4): sets of ground objects ("gobject") per ground material.
// A set has one MatPlacer per "matN" entry; each holds weighted ObjectPlacers (model, weight, sway, scale
// range, axis facing) and a shuffled 128-slot table saying which object goes on which slot. Instances are
// queued per frame into blocks from a shared allocator and drawn with 16 random rotations per object,
// swaying or facing the camera. Names are guesses apart from the strings.
#include "game/common.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
void* memcpy(void* dst, const void* src, size_t n);
int strcasecmp(const char* a, const char* b);
double cos(double x);
double sin(double x);
double fmod(double x, double y);
int fn_801345D8(char* dst, int n, const char* fmt, ...);
void fn_802E30C8(const char* fmt, ...);
void fn_802E317C(const char* fmt, ...);  // fatal
int fn_8012C33C(const char* name);       // file exists
s32 fn_802CAC28(const char* name, int flags);
void gxForgetTexture(s32 tex);
void* fn_802C6B44(const char* name);  // load a model
void fn_802C6C20(void* model);
const char* fn_802C9C24(void* info);  // texture name
s32 fn_802B110C(s32 (*load)(const char*), const char* name);
void RecordStatValue(const char* name, s32* value);
int fn_80129D90(int seed, int lo, int hi);    // random int
f32 fn_80129DC4(int seed, f32 lo, f32 hi);  // random float
f32 fn_801E7E18(void);                      // time
void CalculateBillboardFrame(PlainValMatrix* m);                  // camera facing matrix
s32 fn_802C28C0(void);
void fn_802C8BD0(s32 tex);
void fn_802C8D74(void);
void fn_802DC71C(void* info, s32 tex);
void fn_802DCAE4(void* info, const void* xf, f32 scale);
void fn_802DC8B4(void);
}

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);
void operator delete(void* p);
void operator delete[](void* p);

namespace {

// OVec: valvec3.h's ValVec3.
// One queued instance.
struct ObjLoc {
    ObjLoc(void);
    u16 kind;   // offset 0x0: rotation index
    ValVec3 pos;   // offset 0x4
    f32 scale;  // offset 0x10
};

struct ObjBlock {
    ObjBlock(void);
    ~ObjBlock(void);
    void Init(ObjLoc* p, int n) {
        data = p;
        cap = n;
        count = 0;
    }
    bool CanAdd(void) const { return count + 1 <= cap; }
    ObjLoc* Alloc(void) {
        ObjLoc* p = &data[count];
        count++;
        return p;
    }
    ObjLoc* data;    // offset 0x0
    s32 count;       // offset 0x4
    s32 cap;         // offset 0x8
    ObjBlock* next;  // offset 0xC
};

template <class T>
struct DynVec {
    DynVec(int n, const char* tag = "dsa_buf") {
        // MATCHING-AID: the pointer local moves this down the register order (selfloop.py). The real form is unknown.
        DynVec* self = this;
        self->data = new (tag) T[n];
        self->cap = n;
        self->count = 0;
        self->buf = self->data;
    }
    ~DynVec(void) {
        delete[] buf;
        if (this) {
            data = 0;
            count = 0;
            cap = 0;
        }
    }
    bool CanAdd(void) const { return count + 1 <= cap; }
    T* data;    // offset 0x0
    s32 count;  // offset 0x4
    s32 cap;    // offset 0x8
    T* buf;     // offset 0xC
};

template <class T, int N>
struct InlineVec {
    InlineVec(void) {
        data = buf;
        cap = N;
        count = 0;
    }
    ~InlineVec(void) {
        if (this) {
            data = 0;
            count = 0;
            cap = 0;
        }
    }
    T* Push(const T& v);
    T& Next(void) { return data[count++]; }
    int Count(void);
    T* At(int i);
    T* data;    // offset 0x0
    s32 count;  // offset 0x4
    s32 cap;    // offset 0x8
    T buf[N];   // offset 0xC
};

template <class T, int N>
T* InlineVec<T, N>::Push(const T& v) {
    T* p = &data[count++];
    *p = v;
    return p;
}

template <class T, int N>
int InlineVec<T, N>::Count(void) {
    return count;
}

template <class T, int N>
T* InlineVec<T, N>::At(int i) {
    return &data[i];
}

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

static inline void Iota(s32* a, int n) {
    for (int i = 0; i < n; i++) {
        a[i] = i;
    }
}

template <class T>
inline void Swap(T& a, T& b) {
    T t = a;
    a = b;
    b = t;
}

// Helper name unproven (invented): swaps two elements by unsigned index. The unsigned index keeps IRO from turning
// a[i] into a pointer walker (FACTS IRO-SR-POINTER-VS-OFFSET), which gives retail's offset loop in Shuffle.
template <class T>
inline void SwapAt(T* a, u32 i, u32 j) {
    T t = a[i];
    a[i] = a[j];
    a[j] = t;
}

template <class T>
void Shuffle(T* a, int n) {
    for (int i = 0; i < n - 1; i++) {
        int j = fn_80129D90(0, i + 1, n);
        SwapAt(a, i, j);
    }
}

}  // namespace

template <class T, int N>
struct ObjBlockAlloc {
    ObjBlockAlloc(void) : blocks(0x60) {
        pool = new ("buffer_list[]") T[blocks.cap << 6];
        for (int i = 0; i < blocks.cap; i++) {
            T* p = &pool[i * N];
            ObjBlock* b = &blocks.data[blocks.count++];
            b->data = p;
            b->cap = N;
            b->count = 0;
        }
        blocks.count = 0;
    }
    ~ObjBlockAlloc(void) { SafeDeleteArray(pool); }
    T* pool;                  // offset 0x0
    DynVec<ObjBlock> blocks;  // offset 0x4
};

namespace {

typedef ObjBlockAlloc<ObjLoc, 0x40> ObjAllocator;

struct ObjModel {
    ObjModel(void) { tex = -2; }
    ObjModel(ValueNode* source);
    ~ObjModel(void) {
        if (tex != -2) {
            gxForgetTexture(tex);
            tex = -2;
        }
        if (model) {
            fn_802C6C20(model);
        }
    }
    void* model;  // offset 0x0
    void* info;   // offset 0x4
    s32 tex;      // offset 0x8
};

struct ObjRot {
    f32 m[9];   // offset 0x0
    f32 scale;  // offset 0x24
};

// The rotation part of an ObjRot as three rows (copied row by row).
struct ObjRows {
    ValVec3 r0;  // offset 0x0
    ValVec3 r1;  // offset 0xC
    ValVec3 r2;  // offset 0x18
};

struct ObjXform {
    ObjRows rot;  // offset 0x0
    ValVec3 pos;     // offset 0x24
};

struct ObjList {
    ObjBlock* head;  // offset 0x0
    ObjBlock* tail;  // offset 0x4
};

struct ObjectPlacer {
    ObjectPlacer(ValueNode* node);
    void InitializeFromConfig(ValueNode* node);
    void Spin(void);
    void Draw(ObjXform* x);
    s32 weight;        // offset 0x0
    u8 facing;         // offset 0x4
    f32 sway;          // offset 0x8
    ObjModel* model;   // offset 0xC
    ObjList list;      // offset 0x10
    ObjRot rots[16];   // offset 0x18
    f32 minScale;      // offset 0x298
    f32 maxScale;      // offset 0x29C
    u8 respin;         // offset 0x2A0
    const char* name;  // offset 0x2A4
};

struct MatPlacer {
    MatPlacer(ValueNode* node, int index);
    void Rebuild(void);
    int TotalWeight(void) {
        int total = 0;
        for (int i = 0; i < placers.count; i++) {
            total += placers.data[i]->weight;
        }
        return total;
    }
    void Draw(void);
    void Update(void);
    s32 index;                                // offset 0x0
    u8 clumpy;                                // offset 0x4
    u8 wasClumpy;                             // offset 0x5
    s32 order[128];                           // offset 0x8
    ObjectPlacer* slots[128];                 // offset 0x208
    InlineVec<ObjectPlacer*, 16> placers;     // offset 0x408
};

struct SetPlacer : InlineVec<MatPlacer*, 6> {
    SetPlacer(void);
    const char* name;  // offset 0x24
};

// A SetPlacer read from a node's mat1, mat2, ... children; the base constructor stays out of line.
struct NodeSetPlacer : SetPlacer {
    NodeSetPlacer(ValueNode* node);
};

struct ObjTweak {
    const char* name;      // offset 0x0
    ObjectPlacer* placer;  // offset 0x4
    f32* scales;           // offset 0x8
};

}  // namespace

extern "C" {
bool HasChildNode(ValueNode* n, const char* name);
void* fn_802B2C34(void* (*f)(const char*), const char* a);
}

ModuleTag lbl_8055F9A8;
s32 lbl_8055F9B0;  // triangles drawn
s32 lbl_8055F9B4;  // objects drawn
s32 lbl_8055F9B8;  // instances dropped
ObjAllocator* lbl_8055F9BC;
InlineVec<SetPlacer*, 16> lbl_804BE1FC;

extern "C" {

// Only its string survives in the game.
void ObjDebug(void) { fn_802E30C8("gmat_set"); }

s32 fn_802B1D38(const char* name) {
    bool ok = false;
    if (name && fn_8012C33C(name)) {
        ok = true;
    }
    if (ok) {
        return fn_802CAC28(name, 0);
    }
    return -2;
}

s32 fn_802B1DA0(s32* m) {
    switch (m[0]) {
    case 'SIND':
        return m[8];
    case 'NDL2':
        return m[7] - 2;
    }
    return 1000;
}

bool fn_802B1DE8(ValueNode* n) { return strcasecmp("object", n->GetName()) == 0; }

void fn_802B1E28(void) {
    RecordStatValue("gobjects", &lbl_8055F9B4);
    RecordStatValue("gobject-tris", &lbl_8055F9B0);
    lbl_8055F9BC = new ("objloc-allocator") ObjAllocator;
}

}  // extern "C"

ObjLoc::ObjLoc(void) {}

ObjBlock::~ObjBlock(void) {
    if (this) {
        data = 0;
        count = 0;
        cap = 0;
    }
}
ObjBlock::ObjBlock(void) {
    data = 0;
    cap = 0;
    count = 0;
}

extern "C" {

static inline void FreeSet(SetPlacer* set) { /* Helper name unproven */
    if (set) {
        ObjectPlacer* p;
        int k;
        MatPlacer* m;
        int j;
        for (j = 0; j < set->count; j++) {
            m = set->data[j];
            if (m) {
                for (k = 0; k < m->placers.count; k++) {
                    p = m->placers.data[k];
                    if (p) {
                        SafeDelete(p->model);
                        delete p;
                    }
                }
                m->placers.count = 0;
                m->placers.~InlineVec();
                operator delete(m);
            }
        }
        set->count = 0;
        ((InlineVec<MatPlacer*, 6>*)set)->~InlineVec();
        operator delete(set);
    }
}

void fn_802B1FD4(void) {
    SafeDelete(lbl_8055F9BC);
    for (int i = 0; i < lbl_804BE1FC.count; i++) {
        FreeSet(lbl_804BE1FC.data[i]);
    }
    lbl_804BE1FC.count = 0;
}

inline NodeSetPlacer::NodeSetPlacer(ValueNode* node) {
    for (int i = 1;; i++) {
        char name[16];
        fn_801345D8(name, 16, "mat%d", i);
        if (!HasChildNode(node, name)) {
            break;
        }
        MatPlacer* m = new ("ObjectSetPlacer") MatPlacer(node->FindChild(name), i - 1);
        Push(m);
    }
    this->name = node->GetValue("name");
}

void fn_802B224C(ValueNode* node) {
    if (lbl_804BE1FC.count + 1 > lbl_804BE1FC.cap) {
        return;
    }
    SetPlacer* set = new ("umat-DLO-SetPlacer") NodeSetPlacer(node);
    lbl_804BE1FC.Next() = set;
}

}  // extern "C"

/* Helper name unproven: initialize the actual placer's complete order table. */
static inline void InitializePlacerOrder(MatPlacer* placer) {
    for (int k = 0; k < ARRAY_SIZE(placer->order); k++) {
        placer->order[k] = k;
    }
}

// PROVISIONAL explicit instances are only the actual already-used methods.
template MatPlacer** InlineVec<MatPlacer*, 6>::Push(MatPlacer* const&);

MatPlacer::MatPlacer(ValueNode* node, int i) {
    clumpy = 0;
    wasClumpy = 0;
    InitializePlacerOrder(this);
    Shuffle(order, 128);
    clumpy = wasClumpy = node->GetBool("clumpy", 1);
    int k;
    ValueNode* c;
    for (k = 0; (c = node->GetChildAt(k)) != 0; k++) {
        if (fn_802B1DE8(c)) {
            ObjectPlacer* p = new ("ObjectPlacer") ObjectPlacer(c);
            placers.Push(p);
        }
    }
    Rebuild();
    index = i;
}

// Spreads the weighted objects over the 128 slots, with gaps when the weights leave room.
// A random index below n.
static inline int RandomBelow(const s32& n) { return fn_80129D90(0, 0, n); }
inline void MatPlacer::Rebuild(void) {
    int total = 0;
    for (int i = 0; i < placers.count; i++) {
        total += placers.data[i]->weight;
    }
    if (total > 128) {
        int k = RandomBelow(placers.count);
        do {
            int w;
            ObjectPlacer* p = placers.data[k];
            w = p->weight;
            if (w > 0) {
                p->weight = w - 1;
                total--;
            }
            k = (k + 1) % placers.count;
        } while (total > 128);
    }
    memset(slots, 0, sizeof(slots));
    int left = 128 - total;
    int free = left;
    int at = 0;
    for (int i = 0; i < placers.count; i++) {
        int share = left * 2 / placers.count;
        ObjectPlacer* p = placers.data[i];
        int lim = free;
        lim = share < free ? share : lim;
        if (lim > 0) {
            int gap = order[i & 127] % lim;
            for (int k = 0; k < gap; k++) {
                slots[at++] = 0;
            }
            free -= gap;
        }
        for (int k = 0; k < p->weight; k++) {
            slots[at++] = p;
        }
    }
    if (!clumpy) {
        Shuffle(slots, 128);
    }
}

// PROVISIONAL complete row installation returns the actual destination row.
static inline ValVec3& InstallPlacerRotationRow(ValVec3* row, f32 x, f32 y, f32 z) {
    row->Set(x, y, z);
    return *row;
}
static inline void ScaleInstalledPlacerRow(ValVec3& row, f32 scale) {
    row.x *= scale;
    row.y *= scale;
    row.z *= scale;
}

// PROVISIONAL complete scaled Y-rotation operation from its consumed angle.
static inline void InstallScaledPlacerRotation(ObjRot* r, f32 a) {
    f32 c = cos(a);
    f32 s = sin(a);
    ScaleInstalledPlacerRow(InstallPlacerRotationRow((ValVec3*)&r->m[0], c, 0.0f, -s), r->scale);
    ScaleInstalledPlacerRow(InstallPlacerRotationRow((ValVec3*)&r->m[3], 0.0f, 1.0f, 0.0f), r->scale);
    ScaleInstalledPlacerRow(InstallPlacerRotationRow((ValVec3*)&r->m[6], s, 0.0f, c), r->scale);
}
// PROVISIONAL complete output-bank initialization with its live range owner.
static inline void InitializePlacerRotationBank(ObjRot* out, ObjectPlacer* owner) {
    for (u32 k = 0; k < 16; k++, out++) {
        out->scale = fn_80129DC4(0, owner->minScale, owner->maxScale);
        InstallScaledPlacerRotation(out, fn_80129DC4(0, 0.0f, 6.2831855f));
    }
}
inline void ObjectPlacer::Spin(void) {
    ObjRot* r = rots;
    for (u32 k = 0; k < 16; k++, r++) {
        r->scale = fn_80129DC4(0, minScale, maxScale);
        InstallScaledPlacerRotation(r, fn_80129DC4(0, 0.0f, 6.2831855f));
    }
}

// PROVISIONAL readonly query of the loaded element's drawable surface.
static inline void* QueryGroundSurface(void* element) {
    void* surface = ((void**)element)[3];
    return surface;
}

inline ObjModel::ObjModel(ValueNode* source) {
    const char* file = source->GetValue("model");
    tex = -2;
    if (strcasecmp(file, "nul") == 0) {
        model = 0;
    } else {
        model = fn_802B2C34(fn_802C6B44, file);
        if (model) {
            void* info = ((void**)model)[1];
            const char* tex = fn_802C9C24(info);
            void* surf = QueryGroundSurface(info);
            bool ok = false;
            if (surf) {
                this->tex = fn_802B110C(fn_802B1D38, tex);
                if (this->tex == -2) {
                    fn_802E317C("gobject: Can't find texture %s", tex);
                }
                this->info = surf;
                ok = true;
            }
            if (!ok) {
                fn_802E317C("gobject: model %s provides neither color nor normal IndexedSurface.", file);
            }
        } else {
            fn_802E317C("gobject: Can't load model %s", file);
        }
    }
}

inline void ObjectPlacer::InitializeFromConfig(ValueNode* node) {
    list.tail = 0;
    list.head = 0;
    weight = node->GetInt("weight", 1);
    name = node->GetValue("model");
    sway = node->GetFloat("sway_radius", 0.0f);
    minScale = node->GetFloat("min_scale", 1.0f);
    maxScale = node->GetFloat("max_scale", 1.0f);
    facing = node->GetBool("axis_facing", 0);
    InitializePlacerRotationBank(rots, this);
    respin = 0;
}

template ObjectPlacer** InlineVec<ObjectPlacer*, 16>::Push(ObjectPlacer* const&);

ObjectPlacer::ObjectPlacer(ValueNode* node) {
    model = new ("GroundObject") ObjModel(node);
    InitializeFromConfig(node);
}

extern "C" {

void* fn_802B2C34(void* (*f)(const char*), const char* a) { return f(a); }

bool HasChildNode(ValueNode* n, const char* name) { return n->FindChild(name) != 0; }

}  // extern "C"

SetPlacer::SetPlacer(void) {}

extern "C" {

SetPlacer* FindSetPlacerByName(const char* name) {
    SetPlacer* set = 0;
    for (int i = 0; i < lbl_804BE1FC.count; i++) {
        if (strcasecmp(name, lbl_804BE1FC.data[i]->name) == 0) {
            set = lbl_804BE1FC.data[i];
            break;
        }
    }
    return set;
}

/* Helper name unproven: empties every placer list of a set. */
static inline void ClearPlacerLists(SetPlacer* set) {
    int k;
    for (int i = 0; i < set->count; i++) {
        MatPlacer* m = set->data[i];
        lbl_8055F9BC->blocks.count = 0;
        for (k = 0; k < m->placers.count; k++) {
            ObjectPlacer* p = m->placers.data[k];
            p->list.tail = 0;
            p->list.head = 0;
        }
    }
}

void fn_802B2D24(SetPlacer* set) {
    ClearPlacerLists(set);
    lbl_8055F9B8 = 0;
}

void fn_802B2D94(SetPlacer* set) {
    SetPlacer* s = set;
    lbl_8055F9B4 = 0;
    lbl_8055F9B0 = 0;
    for (int i = 0; i < s->Count(); i++) {
        (*s->At(i))->Draw();
    }
}

}  // extern "C"

inline void ObjectPlacer::Draw(ObjXform* x) {
    ObjBlock* b;
    b = this->list.head;
    if (!b) {
        return;
    }
    if (this->respin) {
        this->Spin();
        this->respin = 0;
    }
    if (this->facing) {
        PlainValMatrix face;
        CalculateBillboardFrame(&face);
        ObjRot* r = this->rots;
        for (int k = 0; k < 16; k++, r++) {
            f32* d = r->m;
            const f32* f = (const f32*)face.basis;
            for (int j = 0; j < 3; j++, d += 3, f += 3) {
                f32 s = r->scale;
                d[0] = f[0] * s;
                d[1] = f[1] * s;
                d[2] = f[2] * s;
            }
        }
    } else if (this->sway > 0.0f) {
        f32 t = fn_801E7E18();
        ObjRot* r = this->rots;
        for (int k = 0; k < sizeof(this->rots) / sizeof(this->rots[0]); k++, r++) {
            r->m[3] = this->sway * (f32)sin((f32)fmod(3.1415927f * k / 5.0f + t, 6.2831855f));
            r->m[5] = this->sway * (f32)cos((f32)fmod(3.1415927f * k / 5.0f + (2.0f * t), 6.2831855f));
        }
    }
    fn_802C8BD0(fn_802C28C0());
    fn_802DC71C(this->model->info, this->model->tex);
    do {
        int n = b->count;
        for (int k = 0; k < n; k++) {
            ObjLoc* l = &b->data[k];
            x->pos.x = l->pos.x;
            x->pos.y = l->pos.y;
            x->pos.z = l->pos.z;
            x->rot = *(const ObjRows*)this->rots[l->kind & 15].m;
            fn_802DCAE4(this->model->info, x, l->scale);
        }
        b = b->next;
    } while (b);
    fn_802DC8B4();
    fn_802C8D74();
}

template int InlineVec<MatPlacer*, 6>::Count(void);

void MatPlacer::Draw(void) {
    for (int i = 0; i < placers.count; i++) {
        ObjXform x;
        placers.data[i]->Draw(&x);
    }
}

template MatPlacer** InlineVec<MatPlacer*, 6>::At(int);

extern "C" {

void ExtractTweakersFromLayer(InlineVec<ObjTweak, 1>* out, u8** clumpy, InlineVec<MatPlacer*, 6>* set, int layer) {
    ObjectPlacer* p;
    int k;
    ObjTweak* t;
    if (layer >= 0 && layer < set->count) {
        const struct { MatPlacer* placer; } layerEntry = {set->data[layer]};
        if (out) {
            u32 offset;
            for (k = 0, offset = 0; k < layerEntry.placer->placers.count && out->count + 1 <= out->cap;
                 ++k, offset += sizeof(ObjectPlacer*)) {
                p = *(ObjectPlacer**)((u8*)layerEntry.placer->placers.data + offset);
                t = &out->data[out->count++];
                t->name = p->name;
                t->placer = p;
                t->scales = &p->minScale;
            }
        }
        if (clumpy) {
            *clumpy = &layerEntry.placer->clumpy;
        }
    } else {
        fn_802E30C8("GetTweakers(%d): This layer index is out of range (%d->%d)", layer, 0, set->count);
    }
}

void fn_802B32E0(SetPlacer* placer) {
    SetPlacer* set = placer;
    for (int i = 0; i < set->Count(); i++) {
        (*set->At(i))->Update();
    }
}

}  // extern "C"

// A scratch list on the stack.
template <class T, int N>
struct LocalVec {
    LocalVec(void) {
        data = buf;
        cap = N;
        count = 0;
    }
    ~LocalVec(void) {
        data = 0;
        count = 0;
        cap = 0;
    }
    void Push(const T& v) {
        T* p = &data[count++];
        *p = v;
    }
    int Find(const T& v) const {
        for (int i = 0; i < count; i++) {
            if (data[i] == v) {
                return i;
            }
        }
        return -1;
    }
    void RemoveAt(int i) {
        if (i >= 0 && i < count) {
            if (i != count - 1) {
                data[i] = data[count - 1];
            }
            count--;
        }
    }
    T* data;    // offset 0x0
    s32 count;  // offset 0x4
    s32 cap;    // offset 0x8
    T buf[N];   // offset 0xC
};

// Rebuilds the slots; if clumping did not change, objects that stay keep their old slots.
void MatPlacer::Update(void) {
    if (wasClumpy != clumpy) {
        Rebuild();
    } else {
        ObjectPlacer* old[128];
        LocalVec<ObjectPlacer*, 128> removed;
        LocalVec<ObjectPlacer*, 128> added;
        memcpy(old, slots, sizeof(slots));
        Rebuild();
        for (int k = 0; k < 128; k++) {
            removed.Push(old[k]);
        }
        for (int k = 0; k < 128; k++) {
            added.Push(slots[k]);
        }
        for (int i = 0; i < removed.count;) {
            int j = added.Find(removed.data[i]);
            if (j != -1) {
                added.RemoveAt(j);
                removed.RemoveAt(i);
            } else {
                i++;
            }
        }
        ObjectPlacer** s;
        for (int k = 0; added.count > 0; k = (k + 1) % 128) {
            s = &old[order[k]];
            if (*s == removed.data[0]) {
                *s = added.data[0];
                added.RemoveAt(0);
                removed.RemoveAt(0);
            }
        }
        memcpy(slots, old, sizeof(slots));
    }
    wasClumpy = clumpy;
}

extern "C" {

ObjList* fn_802B3DA4(InlineVec<MatPlacer*, 6>* set, u16 id, int layer) {
    ObjList* r = 0;
    if (layer >= 0 && layer < set->count) {
        ObjectPlacer* p = set->data[layer]->slots[id & 127];
        r = 0;
        if (p) {
            r = 0;
            if (p->model->model) {
                r = &p->list;
            }
        }
    }
    return r;
}

void fn_802B3E00(ObjList* list, const ValVec3* pos, u16 kind, f32 scale) {
    ObjAllocator* a = lbl_8055F9BC;
    ObjLoc* l = 0;
    ObjBlock* tail = list->tail;
    if (!tail || !tail->CanAdd()) {
        ObjBlock* b = 0;
        if (a->blocks.CanAdd()) {
            b = &a->blocks.data[a->blocks.count++];
            b->count = 0;
            b->next = 0;
        }
        if (b) {
            if (!list->head) {
                list->head = b;
            }
            if (list->tail) {
                list->tail->next = b;
            }
            list->tail = b;
            b->next = 0;
            l = list->tail->Alloc();
        }
    } else {
        l = tail->Alloc();
    }
    if (l) {
        l->pos = *pos;
        l->kind = kind;
        l->scale = scale;
    } else {
        lbl_8055F9B8++;
    }
}

}  // extern "C"




extern "C" int fn_802B3F0C(InlineVec<SetPlacer*, 16>* v) { return v->count; }
