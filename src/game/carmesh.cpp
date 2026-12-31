// Car meshes: loads a 'CMsh' resource, checks its version, byte-swaps its tables and
// turns their file offsets into pointers.
// Talks to: res.
#include "game/common.h"
#include "game/res.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/byteswap.h"
#include "game/carmesh.h"

// Turns a file offset into a pointer, keeping null as null.
template <class T>
static inline void Fix(T*& p, u32 base) {
    if (p) {
        p = (T*)(base + (u32)p);
    } else {
        p = 0;
    }
}

// Turns m's verts, edges, pins and links offsets from base into pointers, byte-swaps their entries and points each
// pin's at to its vertex's pos. (LoadCarMesh calls it when swapping.)
void FixMeshHeaders(PSysDesc* m, u32 base) {
    Fix(m->verts, base);
    Fix(m->edges, base);
    Fix(m->pins, base);
    Fix(m->links, base);
    int i;
    for (i = 0; i < m->nVerts; i++) {
        SwapWords(&m->verts[i], sizeof(PanelVert) / sizeof(u32));
    }
    for (i = 0; i < m->nEdges; i++) {
        SwapWords(&m->edges[i], sizeof(PEdgeDesc) / sizeof(u32));
    }
    for (i = 0; i < m->nPins; i++) {
        SwapWords(&m->pins[i], sizeof(PPinDesc) / sizeof(u32));
        // The file holds the number of the vertex.
        m->pins[i].at = &m->verts[(u32)m->pins[i].at].pos;
    }
    for (i = 0; i < m->nLinks; i++) {
        SwapWords(&m->links[i], sizeof(PLink) / sizeof(u32));
    }
}

// Gets the 'CMsh' car mesh called name, swapping and fixing it on first fetch; panics when missing or not version 0.
CarMesh* LoadCarMesh(const char* name) {
    u32 version = 0;
    bool swap = true;
    CarMesh* mesh = (CarMesh*)ResourceGet(name, 'CMsh', &version, 0, 0, &swap);
    if (!mesh) {
        GamePanic("could not load car mesh %s", name);
    }
    if (version) {
        GamePanic("car mesh version mismatch: %d != %d", version, 0);
    }
    if (swap) {
        SwapWords(mesh, sizeof(CarMesh) / sizeof(u32));
        FixMeshHeaders(mesh, (u32)mesh);
    }
    return mesh;
}

// Drops a resource reference to the car's flapping-part mesh or the menu model's boneset.
void ReleaseCarMesh(CarMesh* mesh) { ReleaseResource(mesh); }
