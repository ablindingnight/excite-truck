// Skag bags (0x802B3FC4-0x802B4FB0): grids of randomly scattered placement points from "skagbag.val".
// Each level of detail ("rad" 1, 2, 4, ...) is a 32x32 grid of cells; a cell points at a bag of points in a
// 2x2 square, split into four quadrants. Root bags are random; a child bag at radius r is built from the four
// parent bags around it, taking points quadrant by quadrant and rescaling them. Each point then looks up six
// ids for the caller. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
void* memcpy(void* dst, const void* src, size_t n);
int strcasecmp(const char* a, const char* b);
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
int RandomIntInRange(int seed, int lo, int hi);    // random int
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
s32 GetPlacedObjectList(void* ctx, u16 id, int slot);
void DebugPrint(const char* fmt, ...);
}

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);
void operator delete(void* p);
void operator delete[](void* p);

namespace {

// A point in a bag.
struct SkagPoint {
    SkagPoint(void);
    f32 x;         // offset 0x0
    f32 y;         // offset 0x4
    u16 id;        // offset 0x8
    u16 quad;      // offset 0xA
    s32 slots[6];  // offset 0xC

    void Place(const f32* pt, f32 size, f32 mid);
    void Unplace(f32* out, f32 size) const;
};

template <class T>
struct SkagVec {
    SkagVec(int n, const char* name = "dsa_buf") {
        data = new (name) T[n];
        cap = n;
        count = 0;
        buf = data;
    }
    ~SkagVec(void) {
        delete[] buf;
        if (this) {
            data = 0;
            count = 0;
            cap = 0;
        }
    }
    void Push(T v) { data[count++] = v; }
    // NOTE (verdict: legitimate source, user-approved via TC 2026-12-02; name unproven): an ordinary address-returning
    // accessor, as TP/TWW m_Do_ext.h `return &mOldFrameTransInfo[i]`; its inline return is a real force-load boundary
    // (CInline_ReturnCheck), handoff/codex_tasks_2026-12-02/REPORT_opendebts.md section 2.
    T* At(int i) { return &data[i]; }
    int Size(void) const { return count; }
    T* data;    // offset 0x0
    s32 count;  // offset 0x4
    s32 cap;    // offset 0x8
    T* buf;     // offset 0xC
};

// Side of the root square. A whole number, so MWCC keeps the load.
const f32 kSkagRootSpan = 2;

// Quadrant tables: four separate arrays (retail hoists a base pointer per array in the SkagBag constructor);
// names unproven.
static const s32 kDx[4] = {0, 1, 1, 0};
static const s32 kDy[4] = {0, 0, 1, 1};
static const f32 kAxes[4][2] = {{1.0f, 1.0f}, {-1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}};
static const f32 kScales[4][2] = {{1.5f, 1.0f}, {1.0f, 1.5f}, {1.0f, 0.5f}, {0.5f, 1.0f}};

}  // namespace (C functions defined below must not be declared inside it)
extern "C" u16 GetNextSkagPointId(void);
namespace {

static inline bool Retry(int& t, int n) { return t++ < n; }

static inline int Twice(int v) { return v * 2 - v; }

// Number of points in a root bag.
static inline int RootCount(ValueNode* node) {
    int lo = node->GetIntValue("min_elems");
    lo = (lo * 2 - lo) / 10;
    int hi = node->GetIntValue("max_elems");
    hi = (hi * 2 - hi) / 10;
    return RandomIntInRange(0, lo, hi + 1);
}

struct SkagBag : SkagVec<SkagPoint> {
    // One random point, kept apart from the others (name unproven).
    void Scatter(SkagPoint* p, int j) {
        int tries = 0;
        while (Retry(tries, 500)) {
            p->x = GetRandomFloatInRange(0, 0.0f, kSkagRootSpan);
            p->y = GetRandomFloatInRange(0, 0.0f, kSkagRootSpan);
            bool far = false;
            for (int k = 0; !far && k < count - 1; k++) {
                f32 d[2];
                SkagPoint* q = &data[j];
                d[1] = q->y - p->y;
                d[0] = q->x - p->x;
                far = d[0] * d[0] + d[1] * d[1] > 0.25f;
            }
            if (!far) {
                break;
            }
        }
        p->id = GetNextSkagPointId();
        memset(p->slots, 0, sizeof(p->slots));
    }
    // A root bag: random points in a 2x2 square, kept apart.
    SkagBag(ValueNode* node)
        : SkagVec<SkagPoint>(RootCount(node)) {
        int j = 0;
        if (j < cap)
        for (; j < cap; j++) {
            Scatter(&data[count++], j);
        }
        for (int k = 0; k < count; k++) {
            SkagPoint* point = At(k);
            point->Place(&data[k].x, kSkagRootSpan, 0.5f);  // centre as a fraction of the size (parameter unproven)
        }
    }
    SkagBag(SkagBag** src, ValueNode* node, int rad, s32** used);
};

struct SkagCell {
    SkagBag* bag;  // offset 0x0
    s32 used;      // offset 0x4
};

template <class T>
void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

}  // namespace (C functions defined below must not be declared inside it)
extern "C" SkagBag* GetRandomSkagBag(const SkagVec<SkagBag*>* v);
namespace {

struct SkagGrid {
    // The root grid: a random root bag in every cell.
    SkagGrid(SkagVec<SkagBag*>* bags) {
        for (int x = 0; x < 32; x++) {
            for (int y = 0; y < 32; y++) {
                cells[y & 31][x & 31].bag = GetRandomSkagBag(bags);
                cells[y & 31][x & 31].used = 0;
            }
        }
        owns = 0;
    }
    SkagGrid(ValueNode* node, int rad);
    ~SkagGrid(void) {
        if (owns) {
            SkagCell* c = &cells[0][0];
            for (u32 k = 0; k < 1024; k++, c++) {
                SafeDelete(c->bag);
            }
        }
    }
    SkagCell cells[32][32];  // offset 0x0
    u8 owns;                 // offset 0x2000
    inline SkagCell* At(s16 x, s16 y);
};

}  // namespace

s32 gSkagOwnerFilter;                 // only grids built for this owner (-1: any)
u16 gNextSkagPointId;                 // next point id
SkagVec<SkagBag*>* gSkagBagTable;  // root bags
SkagGrid* gSkagGrids[128];      // by radius

// Moves a point of a size x size square into the frame of its quadrant.
// NOTE (verdict: legitimate source, user-approved via TC 2026-12-02; helper name unproven): an ordinary 2D dot helper,
// as TP JGeometry.h / TWW 2D dot; its inline return is a real force-load boundary (CInline_ReturnCheck),
// handoff/codex_tasks_2026-12-02/REPORT_opendebts.md section 3.
static inline f32 Dot2(f32 ax, f32 bx, f32 ay, f32 by) { return ax * bx + ay * by; }
inline void SkagPoint::Place(const f32* pt, f32 size, f32 mid) {
    f32 s[2];
    f32 dx = pt[0] - size * mid;
    f32 dy = pt[1] - size * mid;
    u16 q = 0;
    int a = dx + dy > 0.0f;  // int flags (form unproven): bool gives retail's code but another value kind
    f32 ndx = -dx;  /* named local (form unproven): one more low-numbered value keeps size * mid out of f31 */
    int b = ndx + dy > 0.0f;
    if (a) {
        q |= 1;
    }
    if (b) {
        q |= 2;
    }
    u16 map[4] = {2, 3, 1, 0};
    const f32* u;  /* u and v declared before k (form unproven): k then numbers above them */
    const f32* v;
    int k = map[q];  /* local quadrant (form unproven): no reload of quad after the store */
    quad = k;
    f32 t = (pt[1] - size * mid) / size;  /* y ratio first, stored after s[0] (form unproven) */
    s[0] = (pt[0] - size * mid) / size;
    s[1] = t;
    u = kAxes[k];
    v = kAxes[(k + 1) & 3];
    x = Dot2(u[0], s[0], u[1], s[1]);
    y = Dot2(v[0], s[0], v[1], s[1]);
}

// Inverse of Place: back into a size x size square.
// out += a * k for a 2D pair (name and helper unproven).
static inline void AddScaled(f32* o, const f32* a, f32 k) {
    o[0] += a[0] * k;
    o[1] += a[1] * k;
}

inline void SkagPoint::Unplace(f32* out, f32 size) const {
    f32 sx = x * size;
    f32 hx = sx / 2;
    f32 sy = y * size;
    f32 hy = sy / 2;
    int qd = quad;  /* local quadrant (form unproven) */
    out[0] = size / 2.0f;
    out[1] = size / 2.0f;
    AddScaled(out, kAxes[qd], hx);
    AddScaled(out, kAxes[(qd + 1) & 3], hy);
}

// A child grid: one bag per rad x rad block, built from the four parent cells around it.
inline SkagGrid::SkagGrid(ValueNode* node, int rad) {
    int x, y, k;
    SkagGrid* parent = gSkagGrids[rad / 2];
    memset(this, 0, sizeof(cells));
    for (x = 0; x < 32; x += rad) {
        for (y = 0; y < 32; y += rad) {
            SkagBag* bags[4];
            s32* used[4];
            for (k = 0; k < 4; k++) {
                SkagCell* pc = parent->At(x + rad * kDx[k] / 2, y + rad * kDy[k] / 2);
                bags[k] = pc->bag;
                used[k] = &pc->used;
            }
            SkagBag* bag = new ("child-SB") SkagBag(bags, node, rad, used);
            At(x, y)->bag = bag;
            At(x, y)->used = 0;
        }
    }
    owns = 1;
}

extern "C" {

bool IsSkagbagNode(ValueNode* n) { return strcasecmp("skagbag", n->GetName()) == 0; }

u16 GetNextSkagPointId(void) { return gNextSkagPointId++; }

ValueNode* FindSkagbagWithRadOne(ValueNode* root) {
    ValueNode* n;
    for (int i = 0; (n = root->GetChildAt(i)) != 0; i++) {
        if (IsSkagbagNode(n) && n->GetIntValue("rad") == 1) {
            break;
        }
    }
    return n;
}

SkagGrid* GetSkagGrid(int rad, int owner) {
    if (rad >= 0 && (u32)rad < 128) {
        SkagGrid* g = gSkagGrids[rad];
        if (g && (gSkagOwnerFilter == -1 || owner == gSkagOwnerFilter)) {
            return g;
        }
    }
    return 0;
}

// Debug round trip of one point through Place and Unplace; stripped from the game, only its strings survive
// (body and name unproven).
void SkagDebug(SkagPoint* p) {
    DebugPrint("%.2f,%.2f", p->x, p->y);
    p->Place(&p->x, kSkagRootSpan, 0.5f);
    DebugPrint("quadrant %d", p->quad);
    DebugPrint("to-quadpoint %.2f,%.2f", p->x, p->y);
    f32 out[2];
    p->Unplace(out, kSkagRootSpan);
    DebugPrint("back-to-skagpoint %.2f,%.2f", out[0], out[1]);
}

void LoadSkagBags(void) {
    ValueTable* t = TryLoadValueTable("skagbag.val");
    ValueNode* root = t->FindChild("skagbag_matrix");
    if (root) {
        int n = root->GetIntValue("root_skagbags");
        gSkagBagTable = new ("skagbag-table") SkagVec<SkagBag*>(n);
        ValueNode* first = FindSkagbagWithRadOne(root);
        for (int i = 0; i < gSkagBagTable->cap; i++) {
            SkagBag* bag = new ("root-SkagBag") SkagBag(first);
            SkagBag** slot = &gSkagBagTable->data[gSkagBagTable->count++];
            *slot = bag;
        }
        gSkagGrids[1] = new ("Root-SBDM") SkagGrid(gSkagBagTable);
        ValueNode* c;
        for (int i = 0; (c = root->GetChildAt(i)) != 0; i++) {
            if (IsSkagbagNode(c)) {
                int rad = c->GetIntValue("rad");
                if (rad >= 0 && (u32)rad < 128 && rad != 1) {
                    gSkagGrids[rad] = new ("Child-SBDM") SkagGrid(c, rad);
                }
            }
        }
    }
    FreeValueTable(t);
    gSkagOwnerFilter = -1;
}

SkagBag* GetRandomSkagBag(const SkagVec<SkagBag*>* v) { return v->data[RandomIntInRange(0, 0, v->count)]; }

}  // extern "C"

static inline int ChildCount(ValueNode* node, int rad) {
    int lo = rad * (rad * node->GetIntValue("min_elems")) / 10;
    int hi = rad * (rad * node->GetIntValue("max_elems")) / 10;
    return RandomIntInRange(0, lo, hi + 1);
}

SkagBag::SkagBag(SkagBag** src, ValueNode* node, int rad, s32** used)
    : SkagVec<SkagPoint>(ChildCount(node, rad)) {
    f32 half = rad / 2 * kSkagRootSpan;
    f32 size = rad * kSkagRootSpan;
    s32 taken[4] = {0, 0, 0, 0};
    int q = RandomIntInRange(0, 0, 4);
    int i = 0;
    if (i < cap)
    for (; i < cap; i++) {
        int t = 0;
        do {
            q = (q + 1) & 3;
        } while (Retry(t, 100) && taken[q] >= src[q]->count);
        SkagPoint* s = src[q]->At(taken[q]);
        SkagPoint* p = At(count++);
        p->id = s->id;
        memcpy(p->slots, s->slots, sizeof(p->slots));
        f32 at[2];
        f32 pt[2];
        s->Unplace(pt, half);
        at[0] = pt[0];  // copy, then offset in place (the overwritten stores shape retail's schedule)
        at[1] = pt[1];
        at[0] += half * kDx[q];
        at[1] += half * kDy[q];
        p->Place(at, size, 0.5f);
        taken[q]++;
    }
    for (int k = 0; k < 4; k++) {
        *used[k] = taken[k];
    }
}

inline SkagCell* SkagGrid::At(s16 x, s16 y) { return &cells[0][(x & 31) + ((y & 31) << 5)]; }

SkagPoint::SkagPoint(void) {}

extern "C" {

void FreeSkagBags(void) {
    for (u32 i = 0; i < 128; i++) {
        SafeDelete(gSkagGrids[i]);
    }
    for (int i = 0; i < gSkagBagTable->Size(); i++) {
        delete gSkagBagTable->data[i];
    }
    SafeDelete(gSkagBagTable);
}

void ClearSkagOwnerFilter(void) { gSkagOwnerFilter = -1; }

void SetSkagOwnerFilter(s32 owner) { gSkagOwnerFilter = owner; }

static inline void ResolveBag(SkagBag* bag, void* ctx) {
    for (int i = 0; i < bag->count; i++) {
        SkagPoint* p = &bag->data[i];
        for (int s = 0; s < 6; s++) {
            p->slots[s] = GetPlacedObjectList(ctx, p->id, s);
        }
    }
}

static inline void ResolveGrid(SkagGrid* g, void* ctx) {
    SkagCell* c = g->cells[0];
    for (u32 k = 0; k < 1024; k++, c++) {
        if (c->bag) {
            ResolveBag(c->bag, ctx);
        }
    }
}

void ResolveSkagGrids(void* ctx) {
    for (u32 r = 0; r < 128; r++) {
        if (gSkagGrids[r]) {
            ResolveGrid(gSkagGrids[r], ctx);
        }
    }
}

SkagBag* GetSkagBag(s32* used, int x, int y, int rad, int owner) {
    SkagBag* bag = 0;
    SkagGrid* g = GetSkagGrid(rad, owner);
    if (g) {
        SkagCell* c = g->At(x, y);
        *used = c->used;
        bag = c->bag;
        bag = bag->count > 0 ? bag : 0;
    }
    return bag;
}

}  // extern "C"
