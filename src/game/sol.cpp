// Static object lookup ("sol", 0x801B53E4-0x801B5F40): the track's solid objects are sorted into a
// quadtree (cells split until they are under 50 units, objects go into every cell their bounds touch),
// then flattened into one "SOL" block of u16 tables - per cell the first/last entry and the first child
// - that the collision code walks. Touching box ends are flagged first so joined boxes collide smoothly.
// Names are guesses apart from the strings.
// Talks to: sphcoll; used by obstacles.
#include <string.h>
#include "game/common.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/shapes.h"


void* operator new[](size_t size, const char* tag);
void operator delete[](void* p);

extern "C" void NotifyStaticObjectRemoved(StaticCollObject* obj);

// An object in a quadtree cell (0xC).
struct SolEntry {
    StaticCollObject* phob;      // offset 0x0
    s32 index;       // offset 0x4
    SolEntry* next;  // offset 0x8
};

s32 gSolCellCount;  // cells made
s32 gSolEntryCount;  // entries made

class QuadTree {
public:
    QuadTree(void) {
        count = 0;
        children = 0;
        head = 0;
        gSolCellCount++;
    }
    ~QuadTree(void) {
        if (children) {
            delete[] children;
        }
    }

    SolEntry* head;      // offset 0x0
    s32 count;           // offset 0x4
    QuadTree* children;  // offset 0x8
};

struct SolRect {
    f32 x0;  // offset 0x0
    f32 z0;  // offset 0x4
    f32 x1;  // offset 0x8
    f32 z1;  // offset 0xC
};

// The flattened tree, as allocated in one block.
struct SolTable {
    s32 count;                  // offset 0x0
    StaticCollObject** phobs;               // offset 0x4
    s32 entryCount;             // offset 0x8
    u16* entries;               // offset 0xC
    u16* cells;                 // offset 0x10
    void (*free)(SolTable* t);  // offset 0x14
};

struct SolFlatten {
    s32 base;        // offset 0x0
    s32 cellCount;   // offset 0x4
    s32 cellsMade;   // offset 0x8
    u16* cells;      // offset 0xC
    s32 entryCount;  // offset 0x10
    s32 entryMax;    // offset 0x14
    u16* entries;    // offset 0x18
};

s32 gSolEntriesUsed;
SolEntry* gSolEntries;
SolRect gSolObjectBounds;  // bounds of the object being added
SolFlatten gSolFlatten;

extern "C" {

int IsLinkableStaticBox(CollShape* shape) {
    int r = 0;
    if (shape->type == 'BOX ' && shape->surface == 0x6E) {
        r = 1;
    }
    return r;
}

void GetBoxEndsOnGround(CollShape* shape, RVec3* a, RVec3* b) {
    const ValMatrix* m = shape->frame;
    f32 h = ((BoxShape*)shape)->half.z;
    a->x = m->pos.x + m->rot.z.x * h;
    a->y = m->pos.y + m->rot.z.y * h;
    a->z = m->pos.z + m->rot.z.z * h;
    h = -((BoxShape*)shape)->half.z;
    b->x = m->pos.x + m->rot.z.x * h;
    b->y = m->pos.y + m->rot.z.y * h;
    b->z = m->pos.z + m->rot.z.z * h;
    b->y = 0.0f;
    a->y = 0.0f;
}

CollShape* GetStaticCollShape(StaticCollObject* obj) { return obj->shape; }

void LinkTouchingBoxEnds(StaticCollObject* list) {
    for (StaticCollObject* obj = list; obj; obj = obj->next) {
        if (IsLinkableStaticBox(obj->shape)) {
            CollShape* shape = GetStaticCollShape(obj);
            RVec3 a0;
            RVec3 b0;
            GetBoxEndsOnGround(obj->shape, &a0, &b0);
            for (StaticCollObject* q = list; q; q = q->next) {
                if (IsLinkableStaticBox(q->shape)) {
                    CollShape* t = GetStaticCollShape(q);
                    RVec3 a1;
                    RVec3 b1;
                    GetBoxEndsOnGround(q->shape, &a1, &b1);
                    if (PSVECSquareDistance(&a0, &a1) < 0.1f * 0.1f) {
                        ((BoxShape*)shape)->linked_ends |= 1;
                        ((BoxShape*)t)->linked_ends |= 1;
                    }
                    if (PSVECSquareDistance(&a0, &b1) < 0.1f * 0.1f) {
                        ((BoxShape*)shape)->linked_ends |= 1;
                        ((BoxShape*)t)->linked_ends |= 2;
                    }
                    if (PSVECSquareDistance(&b0, &a1) < 0.1f * 0.1f) {
                        ((BoxShape*)shape)->linked_ends |= 2;
                        ((BoxShape*)t)->linked_ends |= 1;
                    }
                    if (PSVECSquareDistance(&b0, &b1) < 0.1f * 0.1f) {
                        ((BoxShape*)shape)->linked_ends |= 2;
                        ((BoxShape*)t)->linked_ends |= 2;
                    }
                }
            }
        }
    }
}

void add_object(StaticCollObject* phob, s32 index, QuadTree* tree, int depth, f32 x0, f32 z0, f32 x1, f32 z1) {
    f32 cx = 0.5f * (x0 + x1);
    f32 cz = 0.5f * (z0 + z1);
    SolRect rects[4] = {{x0, z0, cx, cz}, {cx, z0, x1, cz}, {x0, cz, cx, z1}, {cx, cz, x1, z1}};
    int n = 0;
    u8 hit[4] = {0, 0, 0, 0};
    int last = -1;
    for (int i = 0; i < 4; i++) {
        if (gSolObjectBounds.x0 < rects[i].x1 && gSolObjectBounds.x1 > rects[i].x0 && gSolObjectBounds.z0 < rects[i].z1 &&
            gSolObjectBounds.z1 > rects[i].z0) {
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
        f32 dx = x1 - x0;
        f32 dz = z1 - z0;
        if ((dx > dz ? dx : dz) < 50.0f) {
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

void FlattenSolQuadTree(QuadTree* t, int depth, int i) {
    if (i >= gSolFlatten.cellCount) {
        gSolFlatten.cellCount = i + 1;
    }
    u16* c = &gSolFlatten.cells[i * 4];
    c[0] = gSolFlatten.base;
    c[1] = gSolFlatten.base + (u16)t->count;
    c[3] = 0;
    if (t->children) {
        c[2] = gSolFlatten.cellCount;
    } else {
        c[2] = 0;
    }
    for (SolEntry* e = t->head; e; e = e->next) {
        gSolFlatten.entries[gSolFlatten.entryCount++] = e->index;
    }
    gSolFlatten.base += t->count;
    if (t->children) {
        int child = c[2];
        gSolFlatten.cellCount += 4;
        for (int j = 0; j < 4; j++) {
            FlattenSolQuadTree(&t->children[j], depth + 1, child++);
        }
    }
}

void ResetSolTables(void) {
    gSolCellCount = 0;
    gSolEntryCount = 0;
    memset(&gSolFlatten, 0, sizeof(gSolFlatten));
}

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

void CopyStaticCollObjectList(StaticCollObject** obj, int n, StaticCollObject* other_obj) {
    for (; n > 0; n--) {
        *obj++ = other_obj;
        other_obj = other_obj->next;
    }
}

void FreeSolTable(SolTable* t) {
    for (int i = 0; i < t->count; i++) {
        NotifyStaticObjectRemoved(t->phobs[i]);
        delete t->phobs[i]->shape;
        delete t->phobs[i];
    }
    MemFreeType1(t);
}

int CountStaticCollObjects(StaticCollObject* obj) {
    int n = 0;
    while (obj) {
        obj = obj->next;
        n++;
    }
    return n;
}

SolTable* BuildStaticCollisionTable(StaticCollObject** head) {
    ResetSolTables();
    LinkTouchingBoxEnds(*head);
    int n = CountStaticCollObjects(*head);
    StaticCollObject** list = new ("sobjtable") StaticCollObject*[n];
    CopyStaticCollObjectList(list, n, *head);
    {
        QuadTree root;
        gSolEntriesUsed = 0;
        gSolEntries = (SolEntry*)new ("sobjlnode") u8[0x8000 * sizeof(SolEntry)];
        InsertSolObjects(&root, list, n);
        delete[] list;
        delete[] gSolEntries;
        gSolEntries = 0;
    }
    SolTable* t = (SolTable*)MemAlloc("SOL", n * sizeof(StaticCollObject*) + gSolEntryCount * sizeof(u16) +
                                                    gSolCellCount * 4 * sizeof(u16) + sizeof(SolTable));
    t->count = n;
    t->entryCount = gSolEntryCount;
    t->phobs = (StaticCollObject**)(t + 1);
    t->entries = (u16*)(t->phobs + n);
    t->cells = t->entries + t->entryCount;
    t->free = FreeSolTable;
    CopyStaticCollObjectList(t->phobs, n, *head);
    {
        QuadTree root;
        gSolEntriesUsed = 0;
        gSolEntries = (SolEntry*)new ("sobjlnode") u8[0x8000 * sizeof(SolEntry)];
        InsertSolObjects(&root, t->phobs, t->count);
        memset(&gSolFlatten, 0, sizeof(gSolFlatten));
        gSolFlatten.base = 0;
        gSolFlatten.cellsMade = gSolCellCount;
        gSolFlatten.cells = t->cells;
        gSolFlatten.entryMax = t->entryCount;
        gSolFlatten.entries = t->entries;
        FlattenSolQuadTree(&root, 0, 0);
        delete[] gSolEntries;
        gSolEntries = 0;
        *head = 0;
    }
    return t;
}

}  // extern "C"
