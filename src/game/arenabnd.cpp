// Arena bounds (0x8013990C-0x8013A1E8): polygon bounds read from "boundN" entries of value tables
// ("x, y" pairs), point-in-polygon tests against one bound or a whole set, and the per-event external
// table lookup. Names are guesses apart from the message prefixes.
// Race modes and boost pads use it to tell whether a truck is inside an area (users include
// crushmaster, boostman, deity and orbit).
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/v2.h"
#include "game/gamedb.h"

extern "C" {
int sprintf(char* s, const char* fmt, ...);
int sscanf(const char* s, const char* fmt, ...);
char* strcpy(char* d, const char* s);
char* strncpy(char* d, const char* s, size_t n);
char* strchr(const char* s, int c);
char* strrchr(const char* s, int c);
void DebugPrint(const char* fmt, ...);  // debug print
void* MemAllocType1(const char* tag, s32 size);  // MemAlloc
void MemFreeType1(void* p);                     // MemFree
void ShrinkStackBlock(void* p, s32 shrink);         // MemShrink
ValueTable* TryLoadValueTable(const char* name);     // load value file, quiet
void FreeValueTable(ValueTable* t);
}  // extern "C"

const char* GetTrackResourceFileName(void);

const char* GetEventTypeName(u32 type);
void* operator new(size_t size, const char* tag);

template <typename T, int N>
class FixedArray {
public:
    FixedArray(void) {
        data = storage;
        max = N;
        count = 0;
    }
    ~FixedArray(void) {
        data = 0;
        count = 0;
        max = 0;
    }
    T* data;     // offset 0x0
    s32 count;   // offset 0x4
    s32 max;     // offset 0x8
    T storage[N];
};

#include "game/bound.h"


extern "C" Bound* ParseBoundPoints(ValueNode* n);

template <typename T, int N>
struct ArrayWrap {
    FixedArray<T, N> a;
};

struct BoundSet {
    BoundSet(ValueTable* t) {
        int i;
        ValueNode* n;
        table = t;
        for (i = 0; (n = t->GetChild(i)) != 0; i++) {
            bounds.a.data[bounds.a.count++] = ParseBoundPoints(n);
        }
    }
    ~BoundSet(void) {
        int i;
        for (i = 0; i < bounds.a.count; i++) {
            MemFreeType1(bounds.a.data[i]);
        }
        bounds.a.count = 0;
        if (table) {
            FreeValueTable(table);
        }
        table = 0;
    }
    ValueTable* table;                // offset 0x0
    ArrayWrap<Bound*, 32> bounds;     // offset 0x4
};

#include "game/tableref.h"
#include "game/mathutil.h"

ValueTable* gArenaBoundTable;  // external bound table
ValueNode* gArenaEventNode;   // event values
char gExternalBoundTablePath[0x80];   // external table path

static inline s32 BoundBytes(s32 n) { return n * sizeof(BoundPt) + 8; }

// Shared with boostman.cpp: retail's weak NewBound__Fl uses this unit's "arenabnd" string object.
inline Bound* NewBound(s32 n) {
    Bound* b = (Bound*)MemAllocType1("arenabnd", n * sizeof(BoundPt) + 8);
    b->cap = n;
    b->n = n;
    return b;
}

static inline void Perp(V2* v) {
    const f32 x = v->y;
    v->y = -v->x;
    v->x = x;
}


extern "C" {

int ValidateArenaBoundPoints(ValueNode* n) {
    char buf[0x10];
    int i = 0;
    const char* v;
    do {
        sprintf(buf, "bound%d", i++);
        v = n->GetString(buf, 0);
    } while (v && i < 10000);
    if (i > 0x400) {
        DebugPrint("WARNING: ARENA_BOUND_MAX_POINTS is %d, table %s has %d points!", 0x400, n->GetName(), i);
    }
    if (v) {
        DebugPrint("WARNING: More than 10000 points in bound table %s!!!! Are you insane?!?!?!", n->GetName());
    }
    return i;
}

Bound* ParseBoundPoints(ValueNode* n) {
    char buf[0x10];
    s32 cnt = ValidateArenaBoundPoints(n);
    Bound* b = NewBound(cnt);
    BoundPt* p = b->pts;
    int i = 0;
    const char* v;
    do {
        sprintf(buf, "bound%d", i);
        v = n->GetString(buf, 0);
        if (v) {
            if (sscanf(v, "%f, %f", &p->x, &p->y) == 2) {
                p++;
                i++;
            } else {
                DebugPrint("arenabnd: table \"%s\": bad scan on \"%s\"", n->GetName(), v);
                break;
            }
        }
    } while (v);
    if (i < 3) {
        DebugPrint("arenabnd: table \"%s\": emptying bound, only had %d verts", n->GetName(), b->n);
        i = 0;
    }
    ShrinkStackBlock(b, BoundBytes(b->n) - BoundBytes(i));
    b->cap = i;
    b->n = i;
    return b;
}

int IsPointInBound(const Bound* b, f32 x, f32 y);

int IsCarInBound(CarBody* car, Bound* b) { return IsPointInBound(b, car->mtx.pos.x, car->mtx.pos.z); }

int IsPointInBound(const Bound* b, f32 x, f32 y) {
    const BoundPt* p = b->pts;
    int n = b->n;
    int c = 0;
    for (int i = 0; i < n; p++, i++) {
        const BoundPt* q = &b->pts[(i + 1) % n];
        bool up = p->y < q->y;
        if (up) {
            if (y < p->y || y > q->y) {
                continue;
            }
        } else {
            if (y < q->y || y > p->y) {
                continue;
            }
        }
        {
            V2 e;
            e.x = q->x - p->x;
            e.y = q->y - p->y;
            Perp(&e);
            V2C a(x - p->x, y - p->y);
            const f32 side = e.y;
            if ((e.x * a.x + side * a.y < 0.0f) == up) {
                c++;
            }
        }
    }
    return c & 1;
}

V2 CalculateBoundCenter(const Bound* b) {
    V2C lo;
    V2C hi;
    const BoundPt* p = &b->pts[1];
    hi.x = b->pts[0].x;
    hi.y = b->pts[0].y;
    lo.x = b->pts[0].x;
    lo.y = b->pts[0].y;
    int limit = b->n;
    for (int i = 1; i < limit; i++, p++) {
        lo.x = MinF(p->x, lo.x);
        lo.y = MinF(p->y, lo.y);
        hi.x = MaxF(p->x, hi.x);
        hi.y = MaxF(p->y, hi.y);
    }
    return V2C(Lerp(lo.x, hi.x, 0.5f), Lerp(lo.y, hi.y, 0.5f));
}

BoundSet* LoadBoundSet(const char* name) {
    BoundSet* s = 0;
    ValueTable* t = TryLoadValueTable(name);
    if (t) {
        s = new ("bound_set") BoundSet(t);
    }
    return s;
}

void DeleteBoundSet(BoundSet* s) { delete s; }

static inline int AnyBoundHit(BoundSet* s, f32 x, f32 y) {
    int i;
    for (i = 0; i < s->bounds.a.count; i++) {
        if (IsPointInBound(s->bounds.a.data[i], x, y)) {
            return 1;
        }
    }
    return 0;
}

int IsPointInBoundSet(BoundSet* s, f32 x, f32 y) {
    int i;
    return AnyBoundHit(s, x, y);
}

void LoadEventTable(EventInfo* ev) {
    char buf[0x40];
    char path[0x80];
    sprintf(buf, "c_%s", GetEventTypeName(ev->type));
    const char* name = ev->node->GetString("external_table", buf);
    bool full = strchr(name, '/') != 0;
    if (full) {
        strncpy(path, name, sizeof(path));
    } else {
        sprintf(path, "*%s/%s.va0", GetTrackResourceFileName(), name);
    }
    gArenaBoundTable = TryLoadValueTable(path);
    if (!gArenaBoundTable && !full) {
        strcpy(strrchr(path, '.'), ".val");
        gArenaBoundTable = TryLoadValueTable(path + 1);
    }
    strcpy(gExternalBoundTablePath, path);
    gArenaEventNode = ev->node;
}

void FreeArenaBounds(void) {
    if (gArenaBoundTable) {
        FreeValueTable(gArenaBoundTable);
    }
    gArenaEventNode = 0;
    gExternalBoundTablePath[0] = 0;
}

}  // extern "C"

TableRef::TableRef(const char* what, const char* name) {
    node = 0;
    if (gArenaBoundTable && *name) {
        if (gArenaBoundTable->HasChild(name)) {
            node = gArenaBoundTable->FindChild(name);
        } else {
            DebugPrint("%s: no %s table in \"%s\"", what, name, gExternalBoundTablePath);
        }
    }
    if (!node) {
        node = gArenaEventNode->FindChild(name);
    }
}

TableRef::~TableRef(void) { node = 0; }
