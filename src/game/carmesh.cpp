// Loads the mesh that tells the game how to move parts of a truck model.
// In races the mesh identifies which points on the model follow the wheels, spring-driven body parts
// and aerials. The menu uses the wheel points to set each wheel's height on the displayed truck.
// The first time the game loads a copy of the mesh into memory, it converts the stored numbers to the
// Wii's byte order and locates the parts of the mesh. Later requests can use that same converted copy.
// The race and menu each release the mesh when finished. Other trucks can keep using a shared copy.
// The game stops if it cannot load a requested mesh or if the mesh version is anything other than zero.
// Talks to: carbody, carmodel, caruimod, res, log.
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

// Locate the vertices, edges, pins and links and reverse the byte order of their numbers.
// Each pin names a vertex by number. Make the pin refer directly to that vertex's position.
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

// Check the mesh version on every load. Convert the mesh only once while this copy stays in memory.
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

// Release one use of the mesh. Other trucks can still be using the same copy.
void ReleaseCarMesh(CarMesh* mesh) { ReleaseResource(mesh); }
