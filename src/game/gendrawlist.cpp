// GenericDrawList (0x801E76A8-0x801E78A0): a growable triangle-strip vertex/index buffer with a
// C-style API. Names are guesses apart from the allocation tags.
// Allocation tags "DrawList verts" and "DrawList idxs". Talks to: drsurf (drawing).
#include "game/common.h"
#include "game/moduletag.h"

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

struct DrawVtx {
    f32 x, y, z;  // offset 0x0
    u32 color;    // offset 0xC
    f32 u, v;     // offset 0x10
};

extern "C" void DrawColVtxTriangles(DrawVtx* verts, s32 nverts, u16* idx, s32 nidx);

class GenericDrawList {
public:
    GenericDrawList(s32 max);
    ~GenericDrawList(void);
    void Add(f32 x, f32 y, f32 z, u32 color, f32 u, f32 v, int strip);
    void Draw(void);

    DrawVtx* verts;  // offset 0x0
    s32 count;       // offset 0x4
    s32 max;         // offset 0x8
    u16* idx;        // offset 0xC
    s32 nidx;        // offset 0x10
    s32 maxIdx;      // offset 0x14
};


GenericDrawList::GenericDrawList(s32 n) {
    verts = new ("DrawList verts") DrawVtx[n];
    max = n;
    count = 0;
    s32 index_capacity = (n - 2) * 3;
    idx = new ("DrawList idxs") u16[index_capacity];
    nidx = 0;
    maxIdx = index_capacity;
}

GenericDrawList::~GenericDrawList(void) {
    delete[] idx;
    delete[] verts;
}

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

void GenericDrawList::Draw(void) { DrawColVtxTriangles(verts, count, idx, nidx); }

extern "C" {

GenericDrawList* CreateGenericDrawList(s32 max) { return new ("GenericDrawList") GenericDrawList(max); }

void DeleteGenericDrawList(GenericDrawList* list) { delete list; }

void AddTriangleStrip(GenericDrawList* list, f32 x, f32 y, f32 z, u32 color, f32 u, f32 v, int strip) {
    list->Add(x, y, z, color, u, v, strip);
}

void DrawGenericDrawList(GenericDrawList* list) { list->Draw(); }

}  // extern "C"
