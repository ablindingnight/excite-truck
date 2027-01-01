// Picks the places for the objects scattered over a track's ground.
// A bag is a group of possible positions. The same point can appear at several levels of terrain detail.
// 1. At ground setup, skagbag.val supplies 32 starting bags of four random points each. Each cell of a
//    32 by 32 grid picks one of those bags. Coarser grids cover squares 2, 4, 8 and 16 cells across.
// 2. A coarser bag takes points in turn from four smaller squares. It keeps their IDs and records how
//    many it took from the start of each smaller bag.
// 3. Selecting the ground set looks up six object lists per point using that one ID. Ground drawing uses
//    the list for the cell's material. An empty slot places nothing. Points carried into the coarser grid
//    get full alpha when queued from the finer bag. The rest use the terrain fade.
// 4. Ground teardown frees the grids and bags. The point ID counter carries on across loads.
// Unused: the terrain editor's filter for a single material.
// Talks to: groundvis, objplace, valtable, random, tedash.
#include "game/objplace.h"
#include "game/mem.h"
#include <string.h>
#include "game/simplearray.h"
#include "game/skagbag.h"
#include "game/common.h"
#include "game/random.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/mathutil.h"
#include "game/moduletag.h"
#include "game/v2.h"
#include "game/safedelete.h"

// Quadrant tables: four separate arrays.
static const s32 kDx[4] = {0, 1, 1, 0};
static const s32 kDy[4] = {0, 0, 1, 1};
static const f32 kAxes[4][2] = {{1.0f, 1.0f}, {-1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}};
static const f32 kScales[4][2] = {{1.5f, 1.0f}, {1.0f, 1.5f}, {1.0f, 0.5f}, {0.5f, 1.0f}};

namespace {

// Side of the root square. A whole number, so it is loaded, not folded.
const f32 kSkagRootSpan = 2;

}  // namespace (C functions defined below must not be declared inside it)
u16 GetNextSkagPointId(void);
namespace {

// Tests the old attempt count against the limit, then increments it even when the test fails.
static inline bool Retry(int& t, int n) { return t++ < n; }

// Number of points in a bag: the table gives tenths of a point per unit of area. A root bag has radius 1.
static inline int ChildCount(ValueNode* node, int rad) {
    int lo = rad * (rad * node->GetIntValue("min_elems")) / 10;
    int hi = rad * (rad * node->GetIntValue("max_elems")) / 10;
    return RandomIntInRange(0, lo, hi + 1);
}

}  // namespace

// Pick a position in the root square and assign one ID. The distance loop compares the new point
// with itself (data[j]), so it keeps the first position.
inline void SkagBag::Scatter(SkagPoint* point, int j) {
        int tries = 0;
        while (Retry(tries, 500)) {
            point->x = GetRandomFloatInRange(0, 0.0f, kSkagRootSpan);
            point->y = GetRandomFloatInRange(0, 0.0f, kSkagRootSpan);
            bool far = false;
            for (int k = 0; !far && k < count - 1; k++) {
                f32 d[2];
                SkagPoint* q = &data[j];
                d[1] = q->y - point->y;
                d[0] = q->x - point->x;
                far = d[0] * d[0] + d[1] * d[1] > 0.25f;
            }
            if (!far) {
                break;
            }
        }
        point->id = GetNextSkagPointId();
        memset(point->slots, 0, sizeof(point->slots));
    }

// LoadSkagBags builds each root bag from the rad-1 node, scattering
// ChildCount(node, 1) points and placing them in the kSkagRootSpan square.
inline SkagBag::SkagBag(ValueNode* node)
        : DynamicSimpleArray<SkagPoint>(ChildCount(node, 1)) {
        int j = 0;
        if (j < cap)
        for (; j < cap; j++) {
            Scatter(&data[count++], j);
        }
        for (int k = 0; k < count; k++) {
            SkagPoint* point = At(k);
            point->Place(&data[k].x, kSkagRootSpan, 0.5f);  // centre as a fraction of the size
        }
    }

namespace {

struct SkagCell {
    SkagBag* bag;  // offset 0x0
    // How many of the bag's points the child grid took; groundvis fades only the rest.
    s32 used;      // offset 0x4
};

}  // namespace (C functions defined below must not be declared inside it)
SkagBag* GetRandomSkagBag(const DynamicSimpleArray<SkagBag*>* v);
namespace {

struct SkagGrid {
    // The root grid: a random root bag in every cell.
    SkagGrid(DynamicSimpleArray<SkagBag*>* bags) {
        for (int x = 0; x < 32; x++) {
            for (int y = 0; y < 32; y++) {
                cells[y & 31][x & 31].bag = GetRandomSkagBag(bags);
                cells[y & 31][x & 31].used = 0;
            }
        }
        owns = 0;
    }
    SkagGrid(ValueNode* node, int rad);
    // FreeSkagBags releases cell bags only for grids that own them.
    ~SkagGrid(void) {
        if (owns) {
            SkagCell* c = &cells[0][0];
            for (u32 k = 0; k < 1024; k++, c++) {
                SafeDelete(c->bag);
            }
        }
    }
    // Indexed [y & 31][x & 31]; a child grid fills only every rad-th cell.
    SkagCell cells[32][32];  // offset 0x0
    u8 owns;                 // offset 0x2000
    inline SkagCell* At(s16 x, s16 y);
};

}  // namespace

s32 gSkagOwnerFilter;                 // only grids built for this owner (-1: any)
u16 gNextSkagPointId;                 // next point id
DynamicSimpleArray<SkagBag*>* gSkagBagTable;  // root bags
SkagGrid* gSkagGrids[128];      // by radius

// Choose the sector between two adjacent corners and store how far to step towards each from the centre.
inline void SkagPoint::Place(const f32* pt, f32 size, f32 mid) {
    V2C s;
    f32 dx = pt[0] - size * mid;
    f32 dy = pt[1] - size * mid;
    u16 q = 0;
    bool a = dx + dy > 0.0f;
    bool b = -dx + dy > 0.0f;
    if (a) {
        q |= 1;
    }
    if (b) {
        q |= 2;
    }
    u16 map[4] = {2, 3, 1, 0};
    const f32* u;
    const f32* v;
    int k = map[q];  // Remap the quadrant before picking its two axes.
    quad = k;
    s.Set((pt[0] - size * mid) / size, (pt[1] - size * mid) / size);
    u = kAxes[k];
    v = kAxes[(k + 1) & 3];
    x = Dot2D(u[0], u[1], s.x, s.y);
    y = Dot2D(v[0], v[1], s.x, s.y);
}

// out += a * k for a 2D pair.
static inline void AddScaled(f32* o, const f32* a, f32 k) {
    o[0] += a[0] * k;
    o[1] += a[1] * k;
}

// Writes the point back as a position in a size x size square: starts at (size / 2, size / 2) and adds x and y, each
// scaled by size / 2, along the kAxes entries quad and (quad + 1) & 3.
inline void SkagPoint::Unplace(f32* out, f32 size) const {
    f32 sx = x * size;
    f32 hx = sx / 2;
    f32 sy = y * size;
    f32 hy = sy / 2;
    int qd = quad;  // Use the saved quadrant and the next axis modulo four.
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

// Whether the node is called skagbag (ignoring case).
bool IsSkagbagNode(ValueNode* node) { return strcasecmp("skagbag", node->GetName()) == 0; }

// Gives a root point the current 16-bit ID and advances the counter. Child points copy their source ID.
u16 GetNextSkagPointId(void) { return gNextSkagPointId++; }

// The first skagbag child with rad 1 (NULL when there is none).
ValueNode* FindSkagbagWithRadOne(ValueNode* root) {
    ValueNode* n;
    for (int i = 0; (n = root->GetChildAt(i)) != 0; i++) {
        if (IsSkagbagNode(n) && n->GetIntValue("rad") == 1) {
            break;
        }
    }
    return n;
}

// The grid for a radius below 128, if there is one and the owner filter allows it (no filter, or the same owner);
// else NULL.
SkagGrid* GetSkagGrid(int rad, int owner) {
    if (rad >= 0 && (u32)rad < 128) {
        SkagGrid* g = gSkagGrids[rad];
        if (g && (gSkagOwnerFilter == -1 || owner == gSkagOwnerFilter)) {
            return g;
        }
    }
    return 0;
}

// Unused: round trip through Place and Unplace. The linker drops this debug routine.
void SkagDebug(SkagPoint* point) {
    DebugPrint("%.2f,%.2f", point->x, point->y);
    point->Place(&point->x, kSkagRootSpan, 0.5f);
    DebugPrint("quadrant %d", point->quad);
    DebugPrint("to-quadpoint %.2f,%.2f", point->x, point->y);
    f32 out[2];
    point->Unplace(out, kSkagRootSpan);
    DebugPrint("back-to-skagpoint %.2f,%.2f", out[0], out[1]);
}

// Read skagbag_matrix from skagbag.val. Build the radius 1 grid first, then the larger grids in file order.
// Each needs the grid at half its radius. Clear the material filter after loading.
void LoadSkagBags(void) {
    ValueTable* table = TryLoadValueTable("skagbag.val");
    ValueNode* root = table->FindChild("skagbag_matrix");
    if (root) {
        int n = root->GetIntValue("root_skagbags");
        gSkagBagTable = new ("skagbag-table") DynamicSimpleArray<SkagBag*>(n);
        ValueNode* first = FindSkagbagWithRadOne(root);
        for (int i = 0; i < gSkagBagTable->cap; i++) {
            SkagBag* bag = new ("root-SkagBag") SkagBag(first);
            gSkagBagTable->Push(bag);
        }
        gSkagGrids[1] = new ("Root-SBDM") SkagGrid(gSkagBagTable);
        ValueNode* node;
        for (int i = 0; (node = root->GetChildAt(i)) != 0; i++) {
            if (IsSkagbagNode(node)) {
                int rad = node->GetIntValue("rad");
                if (rad >= 0 && (u32)rad < 128 && rad != 1) {
                    gSkagGrids[rad] = new ("Child-SBDM") SkagGrid(node, rad);
                }
            }
        }
    }
    FreeValueTable(table);
    gSkagOwnerFilter = -1;
}

// A random bag of the array.
SkagBag* GetRandomSkagBag(const DynamicSimpleArray<SkagBag*>* v) { return v->data[RandomIntInRange(0, 0, v->count)]; }

// Cycle among four smaller bags, retrying up to 100 times per point to skip exhausted sources.
// Keep each point's ID, convert its position to the larger square and record how many came from each source.
SkagBag::SkagBag(SkagBag** src, ValueNode* node, int rad, s32** used)
    : DynamicSimpleArray<SkagPoint>(ChildCount(node, rad)) {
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
        SkagPoint* p = Add();
        p->id = s->id;
        memcpy(p->slots, s->slots, sizeof(p->slots));
        V2 at;
        V2 pt;
        s->Unplace(&pt.x, half);
        at = pt;
        at.x += half * kDx[q];
        at.y += half * kDy[q];
        p->Place(&at.x, size, 0.5f);
        taken[q]++;
    }
    for (int k = 0; k < 4; k++) {
        *used[k] = taken[k];
    }
}

// Wraps each coordinate to five bits and returns the cell in the 32 by 32 grid, with X varying fastest.
inline SkagCell* SkagGrid::At(s16 x, s16 y) { return &cells[0][(y & 31) * 32 + (x & 31)]; }

// Leaves the point fields for the bag to fill by scattering a root point or copying and placing a child.
SkagPoint::SkagPoint(void) {}

// Deletes all the grids, the root bags and the root bag table.
void FreeSkagBags(void) {
    for (u32 i = 0; i < 128; i++) {
        SafeDelete(gSkagGrids[i]);
    }
    for (int i = 0; i < gSkagBagTable->Count(); i++) {
        delete gSkagBagTable->data[i];
    }
    SafeDelete(gSkagBagTable);
}

// Clears the filter after ground placements so any fan material index can match an existing grid.
void ClearSkagOwnerFilter(void) { gSkagOwnerFilter = -1; }

// Unused: restrict lookup to the material selected in the terrain editor.
void SetSkagOwnerFilter(s32 owner) { gSkagOwnerFilter = owner; }

// ResolveGrid fills all six object list slots for each point in the bag.
static inline void ResolveBag(SkagBag* bag, SetPlacer* ctx) {
    for (int i = 0; i < bag->count; i++) {
        SkagPoint* p = &bag->data[i];
        for (int s = 0; s < 6; s++) {
            p->slots[s] = GetPlacedObjectList(ctx, p->id, s);
        }
    }
}

// ResolveSkagGrids visits all 1,024 cells here and skips those without a bag.
static inline void ResolveGrid(SkagGrid* grid, SetPlacer* ctx) {
    SkagCell* cell = grid->cells[0];
    for (u32 k = 0; k < 1024; k++, cell++) {
        if (cell->bag) {
            ResolveBag(cell->bag, ctx);
        }
    }
}

// Fills the 6 slots of every point of every grid with GetPlacedObjectList for its id.
void ResolveSkagGrids(SetPlacer* ctx) {
    for (u32 r = 0; r < 128; r++) {
        if (gSkagGrids[r]) {
            ResolveGrid(gSkagGrids[r], ctx);
        }
    }
}

// Look up an aligned cell, wrapping at 32. If the grid matches, report how many points the next level
// took and return the bag unless its count is zero. Without a matching grid, leave used alone.
SkagBag* GetSkagBag(s32* used, s16 x, s16 y, s16 rad, int owner) {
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
