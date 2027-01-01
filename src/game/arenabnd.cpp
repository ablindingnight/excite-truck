// Ground-plane polygons and event tables for Excite Race, Challenge, Versus and Tutorial.
// 1. Read "bound0", "bound1", ... as X,Z pairs up to the first missing or bad pair. Fewer than three gives an
//    empty polygon. An odd crossing count means inside. One polygon is enough for a hit in a set.
//    Respawns use these sets to avoid bad spots or check for a bridge. Crush has no-go areas. Tutorial tests
//    the player's truck against active end polygons until the lesson is done.
// 2. At world setup look for an external event table. TableRef tries it before the event node for "objects"
//    (trackobj.cpp) and "info" (betarace.cpp). The c_excite_beta_race.val tables supply "objects".
//    The table stays through physics resets and replays. World cleanup frees it.
// Talks to: world, raceload, valtable, deity, crushmaster, tutorial, actseq.
#include "game/arenabnd.h"
#include <stdio.h>
#include <string.h>
#include "game/simplearray.h"
#include "game/common.h"
#include "game/raceload.h"
#include "game/race.h"
#include "game/mem.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/v2.h"
#include "game/gamedb.h"
#include "game/v2ops.h"




#include "game/bound.h"



struct BoundSet {
    // Takes ownership of table t from LoadBoundSet and appends one
    // ParseBoundPoints result per child node.
    BoundSet(ValueTable* t) {
        int i;
        ValueNode* node;
        table = t;
        for (i = 0; (node = t->GetChild(i)) != 0; i++) {
            bounds.Push(ParseBoundPoints(node));
        }
    }
    // Releases each bound before clearing the list and freeing the
    // value table, if present.
    ~BoundSet(void) {
        int i;
        for (i = 0; i < bounds.count; i++) {
            MemFreeType1(bounds[i]);
        }
        bounds.Clear();
        if (table) {
            FreeValueTable(table);
        }
        table = 0;
    }
    int Contains(f32 x, f32 y);
    ValueTable* table;                // offset 0x0
    FixedSimpleArray<Bound*, 32> bounds;  // offset 0x4
};

#include "game/tableref.h"
#include "game/mathutil.h"

ValueTable* gArenaBoundTable;  // external bound table
ValueNode* gArenaEventNode;   // event values
char gExternalBoundTablePath[0x80];   // external table path

// Computes the old and used polygon sizes so the parser can return only the unused point storage.
static inline s32 BoundBytes(s32 n) { return n * sizeof(BoundPt) + 8; }




// Count lookups, including the first missing point, up to 10000. The warnings go to silent DebugPrint.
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

// Reads the "x, y" points of a bound; a bound with fewer than 3 points is emptied.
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


// Tests car XZ for action kill bounds and tutorial paths. US shakes lack bounds; the tech demo gets no actzones.
int IsCarInBound(CarBody* car, Bound* b) { return IsPointInBound(b, car->mtx.pos.x, car->mtx.pos.z); }

// Point-in-polygon test: counts the edges whose y range holds y that the point lies on one side
// of, and answers true for an odd count.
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
        V2 e;
        CalculateVectorDifference(&e, to_point, from_point);
        const f32 perp_x = e.y;
        e.y = -e.x;
        e.x = perp_x;
        V2C a(x - from_point->x, y - from_point->y);
        const f32 side = e.y;
        if ((e.x * a.x + side * a.y < 0.0f) == up) {
            crossings++;
        }
    }
    return crossings & 1;
}

// The middle of the polygon's bounding box.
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

// Loads a value table of bounds, or gives 0 when it is missing.
BoundSet* LoadBoundSet(const char* name) {
    BoundSet* s = 0;
    ValueTable* table = TryLoadValueTable(name);
    if (table) {
        s = new ("bound_set") BoundSet(table);
    }
    return s;
}

// Deletes the polygons and table for no-go and teleport regions. The orbit set stays null.
void DeleteBoundSet(BoundSet* s) { delete s; }

// A point lies in the set if any one bound contains it. The search
// stops at the first hit and an empty set returns zero.
inline int BoundSet::Contains(f32 x, f32 y) {
    int i;
    for (i = 0; i < bounds.count; i++) {
        if (IsPointInBound(bounds[i], x, y)) {
            return 1;
        }
    }
    return 0;
}

// Returns whether any bound in the set contains the supplied 2D point.
int IsPointInBoundSet(BoundSet* s, f32 x, f32 y) {
    return s->Contains(x, y);
}

// Try the track's .va0 then .val for external_table, defaulting to c_<event type>. Keep the event node for
// fallback. Unused: taking a name with '/' literally. No shipped external_table value contains one.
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

// WorldEndCommon frees the bounds table if present and clears the event node
// and path. The table pointer stays unchanged.
void FreeArenaBounds(void) {
    if (gArenaBoundTable) {
        FreeValueTable(gArenaBoundTable);
    }
    gArenaEventNode = 0;
    gExternalBoundTablePath[0] = 0;
}

// Finds the named table in the external table first, and in the event's own node if it is not there.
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

// Forgets the borrowed info or objects node without releasing its bounds or event table.
TableRef::~TableRef(void) { node = 0; }
