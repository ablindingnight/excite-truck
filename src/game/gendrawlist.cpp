// GenericDrawList: a growable triangle-strip vertex/index buffer with a
// C-style API.
// Allocation tags "DrawList verts" and "DrawList idxs". Talks to: drsurf (drawing).
#include "game/drsurf.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/gendrawlist.h"


// One vertex of the list. Not a TVtx: its position is plain, so a new array of them needs no setup.
struct DrawVtx {
    f32 x, y, z;  // offset 0x0
    u32 color;    // offset 0xC
    f32 u, v;     // offset 0x10
};


class GenericDrawList {
public:
    GenericDrawList(s32 n);
    ~GenericDrawList(void);
    void Add(f32 x, f32 y, f32 z, u32 color, f32 u, f32 v, int strip);
    void Draw(void);

    DrawVtx* verts;  // offset 0x0
    s32 count;       // offset 0x4
    // Room in verts; never read, so Add does not check it.
    s32 max;         // offset 0x8
    u16* idx;        // offset 0xC
    s32 nidx;        // offset 0x10
    // Room in idx, 3 per triangle of a max-vertex strip; never read.
    s32 maxIdx;      // offset 0x14
};


// CreateGenericDrawList starts with space for n vertices and three
// indices per triangle in a strip of n vertices.
GenericDrawList::GenericDrawList(s32 n) {
    verts = new ("DrawList verts") DrawVtx[n];
    max = n;
    count = 0;
    s32 index_capacity = (n - 2) * 3;
    idx = new ("DrawList idxs") u16[index_capacity];
    nidx = 0;
    maxIdx = index_capacity;
}

// Deletes the draw list's index array and then its vertex array.
GenericDrawList::~GenericDrawList(void) {
    delete[] idx;
    delete[] verts;
}

// Appends a vertex; with strip set, from the second vertex on, it also adds the triangle of the last three (the second
// vertex's starts at index -1). AddTriangleStrip calls it.
void GenericDrawList::Add(f32 x, f32 y, f32 z, u32 color, f32 u, f32 v, int strip) {
    DrawVtx* vertex = &verts[count];
    vertex->x = x;
    vertex->y = y;
    vertex->z = z;
    vertex->color = color;
    vertex->u = u;
    vertex->v = v;
    count++;
    if (strip && count > 1) {
        idx[nidx++] = count - 3;
        idx[nidx++] = count - 2;
        idx[nidx++] = count - 1;
    }
}

// Walks the start/finish triangle indices to send position, color and texture coordinates directly to GX.
void GenericDrawList::Draw(void) { DrawColVtxTriangles(verts, count, idx, nidx); }

// Reserves n vertices and 3 * (n - 2) indices. The ground start/finish line requests 186 vertices.
GenericDrawList* CreateGenericDrawList(s32 max) { return new ("GenericDrawList") GenericDrawList(max); }

// Deletes the start/finish draw list and frees its index and vertex arrays.
void DeleteGenericDrawList(GenericDrawList* list) { delete list; }

// Adds one vertex. A nonzero strip flag appends three indices when the new vertex count exceeds one.
void AddTriangleStrip(GenericDrawList* list, f32 x, f32 y, f32 z, u32 color, f32 u, f32 v, int strip) {
    list->Add(x, y, z, color, u, v, strip);
}

// Draws the stored ground start/finish triangles after the wrapper's sphere passes the screen test.
void DrawGenericDrawList(GenericDrawList* list) { list->Draw(); }
