// Arena bounds (0x8013990C-0x8013A1E8): polygon bounds read from "boundN" entries of value tables
// ("x, y" pairs), point-in-polygon tests against one bound or a whole set, and the per-event external
// table lookup. Names are guesses apart from the message prefixes.
// Race modes and boost pads use it to tell whether a truck is inside an area (users include
// crushmaster, boostman, deity and orbit).
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/race.h"
#include "game/mem.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/v2.h"
#include "game/gamedb.h"


const char* GetTrackResourceFileName(void);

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


extern "C" Bound* ParseBoundPoints(ValueNode* node);

template <typename T, int N>
struct ArrayWrap {
    FixedArray<T, N> a;
};

struct BoundSet {
    BoundSet(ValueTable* t) {
        int i;
        ValueNode* node;
        table = t;
        for (i = 0; (node = t->GetChild(i)) != 0; i++) {
            bounds.a.data[bounds.a.count++] = ParseBoundPoints(node);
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
    Bound* b = (Bound*)MemAlloc("arenabnd", n * sizeof(BoundPt) + 8);
    b->cap = n;
    b->n = n;
    return b;
}



extern "C" {

int ValidateArenaBoundPoints(ValueNode* node) {
    char buf[0x10];
    int i = 0;
    const char* point_text;
    do {
        sprintf(buf, "bound%d", i++);
        point_text = node->GetString(buf, 0);
    } while (point_text && i < 10000);
    if (i > 0x400) {
        DebugPrint("WARNING: ARENA_BOUND_MAX_POINTS is %d, table %s has %d points!", 0x400, node->GetName(), i);
    }
    if (point_text) {
        DebugPrint("WARNING: More than 10000 points in bound table %s!!!! Are you insane?!?!?!", node->GetName());
    }
    return i;
}

Bound* ParseBoundPoints(ValueNode* node) {
    char buf[0x10];
    s32 cnt = ValidateArenaBoundPoints(node);
    Bound* bound = NewBound(cnt);
    BoundPt* point = bound->pts;
    int i = 0;
    const char* point_text;
    do {
        sprintf(buf, "bound%d", i);
        point_text = node->GetString(buf, 0);
        if (point_text) {
            if (sscanf(point_text, "%f, %f", &point->x, &point->y) == 2) {
                point++;
                i++;
            } else {
                DebugPrint("arenabnd: table \"%s\": bad scan on \"%s\"", node->GetName(), point_text);
                break;
            }
        }
    } while (point_text);
    if (i < 3) {
        DebugPrint("arenabnd: table \"%s\": emptying bound, only had %d verts", node->GetName(), bound->n);
        i = 0;
    }
    ShrinkStackBlock(bound, BoundBytes(bound->n) - BoundBytes(i));
    bound->cap = i;
    bound->n = i;
    return bound;
}

int IsPointInBound(const Bound* b, f32 x, f32 y);

int IsCarInBound(CarBody* car, Bound* b) { return IsPointInBound(b, car->mtx.pos.x, car->mtx.pos.z); }

int IsPointInBound(const Bound* b, f32 x, f32 y) {
    const BoundPt* from_point = b->pts;
    int n = b->n;
    int crossings = 0;
    for (int i = 0; i < n; from_point++, i++) {
        const BoundPt* to_point = &b->pts[(i + 1) % n];
        bool up = from_point->y < to_point->y;
        if (up) {
            if (y < from_point->y || y > to_point->y) {
                continue;
            }
        } else {
            if (y < to_point->y || y > from_point->y) {
                continue;
            }
        }
        {
            V2 e;
            e.x = to_point->x - from_point->x;
            e.y = to_point->y - from_point->y;
            const f32 perp_x = e.y;
            e.y = -e.x;
            e.x = perp_x;
            V2C a(x - from_point->x, y - from_point->y);
            const f32 side = e.y;
            if ((e.x * a.x + side * a.y < 0.0f) == up) {
                crossings++;
            }
        }
    }
    return crossings & 1;
}

V2C CalculateBoundCenter(const Bound* b) {
    V2C lo;
    V2C hi;
    const BoundPt* point = &b->pts[1];
    hi.x = b->pts[0].x;
    hi.y = b->pts[0].y;
    lo.x = b->pts[0].x;
    lo.y = b->pts[0].y;
    int limit = b->n;
    for (int i = 1; i < limit; i++, point++) {
        lo.x = MinF(point->x, lo.x);
        lo.y = MinF(point->y, lo.y);
        hi.x = MaxF(point->x, hi.x);
        hi.y = MaxF(point->y, hi.y);
    }
    return V2C(Lerp(lo.x, hi.x, 0.5f), Lerp(lo.y, hi.y, 0.5f));
}

BoundSet* LoadBoundSet(const char* name) {
    BoundSet* s = 0;
    ValueTable* table = TryLoadValueTable(name);
    if (table) {
        s = new ("bound_set") BoundSet(table);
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
