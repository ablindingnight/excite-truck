#ifndef GAME_CARMESH_H
#define GAME_CARMESH_H
// A car's flapping-parts mesh (carmesh.cpp loads it, resource type 'CMsh'; 0xE0 bytes): the spring system's description, then
// which points of the car model it moves. Names unproven.
#include "game/common.h"

struct CarMeshAerial {
    f32 unkA8;  // offset 0x0: 1 - this is the spring's stiffness
    s32 point;  // offset 0x4
};

struct CarMesh {
    void* verts;    // offset 0x0: the spring system (ppsys.cpp's PSysDesc)
    void* edges;    // offset 0x4
    void* pins;     // offset 0x8
    void* links;    // offset 0xC
    s32 nVerts;     // offset 0x10
    s32 nEdges;     // offset 0x14
    s32 nPins;      // offset 0x18
    s32 nLinks;     // offset 0x1C
    s32 vert[32];   // offset 0x20: the spring vertex each point follows
    s32 first;      // offset 0xA0
    s32 count;      // offset 0xA4
    CarMeshAerial aerials[4];  // offset 0xA8
    s32 nAerials;   // offset 0xC8
    s32 wheelPoint[4];  // offset 0xCC
    s32 nPoints;    // offset 0xDC
};

#endif
