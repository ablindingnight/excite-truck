// Stores and draws the textured white squares of the start/finish line on the ground.
// Excite Race, Versus and Ring Challenge can use the line unless the event hides it.
// Gate and Crush skip the line. Tutorial skips it from the lesson list onward.
// The squares fade toward the ends of the line. Each square follows the ground and uses four corners
// to make two triangles, separate from the next square. The list has room for 186 corners and never grows.
// The game checks whether a sphere enclosing the line is in view before drawing the squares.
// Race effects cleanup frees the list.
// Talks to: sfline, mrender, drsurf.
#include "game/drsurf.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/gendrawlist.h"


// One corner with its position, colour and place on the square texture.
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
    // Number of corners reserved at the start. Adding a corner does not check this limit.
    s32 max;         // offset 0x8
    u16* idx;        // offset 0xC
    s32 nidx;        // offset 0x10
    // Space for three corner numbers per triangle. With 186 corners the list reserves room for 184
    // triangles, as if each corner after the first two added one triangle. Each square actually starts
    // with two corners of its own before adding triangles. The game never checks the reserved limit.
    s32 maxIdx;      // offset 0x14
};


// Reserves all the space for corners and triangles before the first square.
GenericDrawList::GenericDrawList(s32 n) {
    verts = new ("DrawList verts") DrawVtx[n];
    max = n;
    count = 0;
    s32 index_capacity = (n - 2) * 3;
    idx = new ("DrawList idxs") u16[index_capacity];
    nidx = 0;
    maxIdx = index_capacity;
}

// Frees the corner numbers, then the corners themselves.
GenericDrawList::~GenericDrawList(void) {
    delete[] idx;
    delete[] verts;
}

// Adds one corner. The first two corners start a square without joining it to the preceding one.
// The third corner makes a triangle with the first two. The fourth makes another with the second and third.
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

// Sends the corners to the graphics chip in triangle order.
void GenericDrawList::Draw(void) { DrawColVtxTriangles(verts, count, idx, nidx); }

// Makes an empty list with a fixed limit on the number of corners.
GenericDrawList* CreateGenericDrawList(s32 max) { return new ("GenericDrawList") GenericDrawList(max); }

// Frees the line and its triangles.
void DeleteGenericDrawList(GenericDrawList* list) { delete list; }

// Adds a corner. The game asks for a triangle only at the third and fourth corners of each square.
// Each triangle joins the new corner to the previous two.
void AddTriangleStrip(GenericDrawList* list, f32 x, f32 y, f32 z, u32 color, f32 u, f32 v, int strip) {
    list->Add(x, y, z, color, u, v, strip);
}

// Draws the stored triangles after the visibility test.
void DrawGenericDrawList(GenericDrawList* list) { list->Draw(); }
