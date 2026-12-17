// Car meshes (0x801D1C68-0x801D21C0): loads a 'CMsh' resource, checks its version, byte-swaps its tables and
// turns their file offsets into pointers. Names are guesses apart from the messages.
// Talks to: res.
#include "game/common.h"
#include "game/res.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/byteswap.h"
#include "game/carmesh.h"


struct MeshVert {
    void Swap(void) {
        for (int i = 0; i < sizeof(w) / sizeof(w[0]); i++) {
            SwapWord(&w[i]);
        }
    }
    u32 w[5];
};

struct MeshFace {
    void Swap(void) {
        for (int i = 0; i < sizeof(w) / sizeof(w[0]); i++) {
            SwapWord(&w[i]);
        }
    }
    u32 w[4];
};

struct MeshStrip {
    void Swap(void) {
        SwapWord(&w[0]);
        SwapWord(&w[1]);
        SwapWord(&vert);
    }
    u32 w[2];
    MeshVert* vert;  // offset 0x8
};

struct MeshBone {
    void Swap(void) {
        for (int i = 0; i < sizeof(w) / sizeof(w[0]); i++) {
            SwapWord(&w[i]);
        }
    }
    u32 w[7];
};

struct MeshHeader {
    MeshVert* verts;    // offset 0x0
    MeshFace* faces;    // offset 0x4
    MeshStrip* strips;  // offset 0x8
    MeshBone* bones;    // offset 0xC
    s32 numVerts;       // offset 0x10
    s32 numFaces;       // offset 0x14
    s32 numStrips;      // offset 0x18
    s32 numBones;       // offset 0x1C
};

// Turns a file offset into a pointer, keeping null as null.
static inline void Fix(void** p, u32 base) {
    if (*p) {
        *p = (void*)(base + (u32)*p);
    } else {
        *p = 0;
    }
}

struct MeshPart {
    void Swap(void) {
        for (int i = 0; i < 7; i++) {
            SwapWordLocal(&w[i]);
        }
    }
    u32 w[7];
};


extern "C" {

void FixMeshHeaders(MeshHeader* m, u32 base) {
    Fix((void**)&m->verts, base);
    Fix((void**)&m->faces, base);
    Fix((void**)&m->strips, base);
    Fix((void**)&m->bones, base);
    MeshVert* vertex;
    int iv;
    MeshFace* face;
    int jf;
    MeshStrip* strip;
    int ks;
    MeshBone* bone;
    int lb;
    for (iv = 0; iv < m->numVerts; iv++) {
        vertex = &m->verts[iv];
        vertex->Swap();
    }
    for (jf = 0; jf < m->numFaces; jf++) {
        face = &m->faces[jf];
        face->Swap();
    }
    for (ks = 0; ks < m->numStrips; ks++) {
        strip = &m->strips[ks];
        strip->Swap();
        m->strips[ks].vert = &m->verts[(u32)m->strips[ks].vert];
    }
    for (lb = 0; lb < m->numBones; lb++) {
        bone = &m->bones[lb];
        bone->Swap();
    }
}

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
        for (int i = 0; i < 8; i++) {
            ((MeshPart*)mesh)[i].Swap();
        }
        FixMeshHeaders((MeshHeader*)mesh, (u32)mesh);
    }
    return mesh;
}

void ReleaseCarMesh(CarMesh* mesh) { ReleaseResource(mesh); }

}  // extern "C"
