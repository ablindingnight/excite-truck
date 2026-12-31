// Static object lookup ("sol"): the track's solid objects are sorted into a
// quadtree (cells split until they are under 50 units, objects go into every cell their bounds touch),
// then flattened into one "SOL" block of u16 tables - per cell the first/last entry and the first child
// - that the collision code walks. Touching box ends are flagged first so joined boxes collide smoothly.
// trackobj calls BuildStaticCollisionTable to build the SOL block.
#include "game/sphcoll.h"
#include <string.h>
#include "game/common.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/shapes.h"
#include "game/maxf.h"
#include "game/solgroup.h"
#include "game/vec3_inl.h"
#include "game/sol.h"




// An object in a quadtree cell (0xC).
struct SolEntry {
    StaticCollObject* phob;      // offset 0x0
    // The object's index in the list InsertSolObjects was given.
    s32 index;       // offset 0x4
    SolEntry* next;  // offset 0x8
};

s32 gSolCellCount;  // cells made
s32 gSolEntryCount;  // entries made

class QuadTree {
public:
    // Clears count, children and head and increments gSolCellCount.
    QuadTree(void) {
        count = 0;
        children = 0;
        head = 0;
        gSolCellCount++;
    }
    // Deletes the child array when present, recursively destroying the subtrees.
    ~QuadTree(void) {
        if (children) {
            delete[] children;
        }
    }

    SolEntry* head;      // offset 0x0
    s32 count;           // offset 0x4
    // Four quadrants, or null for a leaf.
    QuadTree* children;  // offset 0x8
};

struct SolRect {
    f32 x0;  // offset 0x0
    f32 z0;  // offset 0x4
    f32 x1;  // offset 0x8
    f32 z1;  // offset 0xC
};

// How far FlattenSolQuadTree has got, and the arrays it fills.
struct SolFlatten {
    // Index entries given out to nodes so far.
    s32 base;        // offset 0x0
    // Nodes assigned so far.
    s32 cellCount;   // offset 0x4
    // gSolCellCount; never read.
    s32 cellsMade;   // offset 0x8
    QuadNode* cells;  // offset 0xC
    s32 entryCount;  // offset 0x10
    // The table's index_count; never read.
    s32 entryMax;    // offset 0x14
    u16* entries;    // offset 0x18
};

s32 gSolEntriesUsed;
SolEntry* gSolEntries;
SolRect gSolObjectBounds;  // bounds of the object being added
SolFlatten gSolFlatten;

// Accepts only BOX shapes with surface 0x6E as candidates for linking touching ends.
int IsLinkableStaticBox(CollShape* shape) {
    return shape->type == 'BOX ' && shape->surface == 0x6E;
}

// Gives the two ends of a box shape on the ground: its frame position plus and minus half.z along the frame's rot.z
// into a and b, with y set to 0 for both.
void GetBoxEndsOnGround(CollShape* shape, RVec3* a, RVec3* b) {
    const BoxShape* box = (const BoxShape*)shape;
    const ValMatrix* m = shape->frame;
    f32 h = box->half.z;
    AddScaledVec3(a, m->pos, m->rot.z, h);
    h = -box->half.z;
    AddScaledVec3(b, m->pos, m->rot.z, h);
    b->y = 0.0f;
    a->y = 0.0f;
}

// Unused box linking helper. Returns the shape for a surface 110 box in the list built at race setup.
CollShape* GetStaticCollShape(StaticCollObject* obj) { return obj->shape; }

// For each linkable box in the list ('BOX ' with surface 0x6E), compares its two ends on the ground (centre plus and
// minus half.z along rot.z, y 0) with those of every linkable box, itself included: ends closer than 0.1 set 1 (+z end)
// or 2 (-z end) in linked_ends of the box each end belongs to, so every linkable box gets both from itself.
void LinkTouchingBoxEnds(StaticCollObject* list) {
    for (StaticCollObject* obj = list; obj; obj = obj->next) {
        if (IsLinkableStaticBox(obj->shape)) {
            BoxShape* shape = (BoxShape*)GetStaticCollShape(obj);
            RVec3 a0;
            RVec3 b0;
            GetBoxEndsOnGround(obj->shape, &a0, &b0);
            for (StaticCollObject* q = list; q; q = q->next) {
                if (IsLinkableStaticBox(q->shape)) {
                    BoxShape* t = (BoxShape*)GetStaticCollShape(q);
                    RVec3 a1;
                    RVec3 b1;
                    GetBoxEndsOnGround(q->shape, &a1, &b1);
                    if (PSVECSquareDistance(&a0, &a1) < 0.1f * 0.1f) {
                        shape->linked_ends |= 1;
                        t->linked_ends |= 1;
                    }
                    if (PSVECSquareDistance(&a0, &b1) < 0.1f * 0.1f) {
                        shape->linked_ends |= 1;
                        t->linked_ends |= 2;
                    }
                    if (PSVECSquareDistance(&b0, &a1) < 0.1f * 0.1f) {
                        shape->linked_ends |= 2;
                        t->linked_ends |= 1;
                    }
                    if (PSVECSquareDistance(&b0, &b1) < 0.1f * 0.1f) {
                        shape->linked_ends |= 2;
                        t->linked_ends |= 2;
                    }
                }
            }
        }
    }
}

// Files the object (its bounds are in gSolObjectBounds) under quadtree cell x0..x1, z0..z1: bounds touching one
// quadrant go down into that child; touching several, the object is kept here as an entry if the cell's longer side
// is under 50, else it goes into each touched child. Touching none is fatal. Children are made as needed.
void add_object(StaticCollObject* phob, s32 index, QuadTree* tree, int depth, f32 x0, f32 z0, f32 x1, f32 z1) {
    f32 cx = 0.5f * (x0 + x1);
    f32 cz = 0.5f * (z0 + z1);
    SolRect rects[4] = {{x0, z0, cx, cz}, {cx, z0, x1, cz}, {x0, cz, cx, z1}, {cx, cz, x1, z1}};
    int n = 0;
    u8 hit[4] = {0, 0, 0, 0};
    int last = -1;
    // Test gSolObjectBounds against all 4 child quadrants and count how many overlap.
    for (int i = 0; i < 4; i++) {
        if (gSolObjectBounds.x0 < rects[i].x1 && gSolObjectBounds.x1 > rects[i].x0 &&
            gSolObjectBounds.z0 < rects[i].z1 && gSolObjectBounds.z1 > rects[i].z0) {
            hit[i] = 1;
            last = i;
            n++;
        }
    }
    if (n == 0) {
        GamePanic("sol:add_object(): Object not in any square");
    } else if (n == 1) {
        if (!tree->children) {
            tree->children = new ("QuadTree::children") QuadTree[4];
        }
        add_object(phob, index, &tree->children[last], depth + 1, rects[last].x0, rects[last].z0, rects[last].x1,
                    rects[last].z1);
    } else {
        // When overlapping several quadrants, keep it in this cell if the cell's longer side is < 50; else recurse
        // into each hit.
        f32 dx = x1 - x0;
        f32 dz = z1 - z0;
        if ((MaxF(dx, dz)) < 50.0f) {
            SolEntry* e = &gSolEntries[gSolEntriesUsed++];
            e->phob = phob;
            e->index = index;
            e->next = tree->head;
            tree->head = e;
            tree->count++;
            gSolEntryCount++;
        } else {
            if (!tree->children) {
                tree->children = new ("QuadTree::children") QuadTree[4];
            }
            for (int i = 0; i < 4; i++) {
                if (hit[i]) {
                    add_object(phob, index, &tree->children[i], depth + 1, rects[i].x0, rects[i].z0, rects[i].x1,
                                rects[i].z1);
                }
            }
        }
    }
}

// Writes quadtree cell t into node i of gSolFlatten.cells: first..end over its entries' object indices (appended to
// the index table), child the node where its four children start (reserved after the nodes so far) or 0 for a leaf;
// then flattens the children there.
void FlattenSolQuadTree(QuadTree* t, int depth, int i) {
    if (i >= gSolFlatten.cellCount) {
        gSolFlatten.cellCount = i + 1;
    }
    QuadNode* c = &gSolFlatten.cells[i];
    c->first = gSolFlatten.base;
    c->end = gSolFlatten.base + (u16)t->count;
    c->pad6 = 0;
    if (t->children) {
        c->child = gSolFlatten.cellCount;
    } else {
        c->child = 0;
    }
    for (SolEntry* e = t->head; e; e = e->next) {
        gSolFlatten.entries[gSolFlatten.entryCount++] = e->index;
    }
    gSolFlatten.base += t->count;
    if (t->children) {
        int child = c->child;
        gSolFlatten.cellCount += 4;
        for (int j = 0; j < 4; j++) {
            FlattenSolQuadTree(&t->children[j], depth + 1, child++);
        }
    }
}

// Zeros the static collision cell and entry counts and clears the quadtree flattening state.
void ResetSolTables(void) {
    gSolCellCount = 0;
    gSolEntryCount = 0;
    memset(&gSolFlatten, 0, sizeof(gSolFlatten));
}

// For each of the n objects in list, sets gSolObjectBounds to its shape's bounds widened by 4.0f in x and z and calls
// add_object with the object, its list index, t and a root square of -4000000.0f to 4000000.0f.
void InsertSolObjects(QuadTree* t, StaticCollObject** list, int n) {
    for (int i = 0; i < n; i++) {
        RVec3 min;
        RVec3 max;
        list[i]->shape->GetBounds(&min, &max);
        gSolObjectBounds.x0 = min.x - 4.0f;
        gSolObjectBounds.z0 = min.z - 4.0f;
        gSolObjectBounds.x1 = max.x + 4.0f;
        gSolObjectBounds.z1 = max.z + 4.0f;
        add_object(list[i], i, t, 0, -4000000.0f, -4000000.0f, 4000000.0f, 4000000.0f);
    }
}

// Walks n next links starting at other_obj, storing each pointer into obj[0..n-1] (does nothing if n <= 0).
void CopyStaticCollObjectList(StaticCollObject** obj, int n, StaticCollObject* other_obj) {
    for (; n > 0; n--) {
        *obj++ = other_obj;
        other_obj = other_obj->next;
    }
}

// ReleaseSolGroups uses this callback to notify each object, delete its shape
// and the object, then free the table.
void FreeSolTable(SolGroup* t) {
    for (int i = 0; i < t->count; i++) {
        t->items[i]->NotifyRemoved();
        delete t->items[i]->shape;
        delete t->items[i];
    }
    MemFreeType1(t);
}

// BuildStaticCollisionTable counts the linked objects to size the table.
int CountStaticCollObjects(StaticCollObject* obj) {
    int n = 0;
    while (obj) {
        obj = obj->next;
        n++;
    }
    return n;
}

// Builds the track's "SOL" block from the static object list: links touching box ends, builds the quadtree once to
// count its cells and entries, allocates the block (SolGroup, object pointers, u16 index table, nodes; freed by
// FreeSolTable), builds the tree again over the block's objects and flattens it in, clears *head and returns the block.
SolGroup* BuildStaticCollisionTable(StaticCollObject** head) {
    ResetSolTables();
    LinkTouchingBoxEnds(*head);
    int n = CountStaticCollObjects(*head);
    StaticCollObject** list = new ("sobjtable") StaticCollObject*[n];
    CopyStaticCollObjectList(list, n, *head);
    {
        QuadTree root;
        gSolEntriesUsed = 0;
        gSolEntries = new ("sobjlnode") SolEntry[0x8000];
        InsertSolObjects(&root, list, n);
        delete[] list;
        delete[] gSolEntries;
        gSolEntries = 0;
    }
    SolGroup* t = (SolGroup*)MemAlloc("SOL", sizeof(SolGroup) + n * sizeof(StaticCollObject*) +
                                                 gSolEntryCount * sizeof(u16) + gSolCellCount * sizeof(QuadNode));
    t->count = n;
    t->index_count = gSolEntryCount;
    t->items = (StaticCollObject**)(t + 1);
    t->index = (u16*)(t->items + n);
    t->nodes = (QuadNode*)(t->index + t->index_count);
    t->release = FreeSolTable;
    CopyStaticCollObjectList(t->items, n, *head);
    QuadTree root;
    gSolEntriesUsed = 0;
    gSolEntries = new ("sobjlnode") SolEntry[0x8000];
    InsertSolObjects(&root, t->items, t->count);
    memset(&gSolFlatten, 0, sizeof(gSolFlatten));
    gSolFlatten.base = 0;
    gSolFlatten.cellsMade = gSolCellCount;
    gSolFlatten.cells = t->nodes;
    gSolFlatten.entryMax = t->index_count;
    gSolFlatten.entries = t->index;
    FlattenSolQuadTree(&root, 0, 0);
    delete[] gSolEntries;
    gSolEntries = 0;
    *head = 0;
    return t;
}
