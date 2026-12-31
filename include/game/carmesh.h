#ifndef GAME_CARMESH_H
#define GAME_CARMESH_H
// carmesh.cpp loads this 0xE0-byte CMsh resource for flapping car parts. The spring system description
// comes first, followed by the points it moves on the car model.
#include "game/psys.h"

struct CarMeshAerial {
    f32 flexibility;  // offset 0x0: 1 - this is the spring's stiffness
    s32 point;  // offset 0x4
};

// CarBody uses this particle system description to map body particles, aerials and wheels to mesh points.
// CarUIModel uses the wheel points to set bone offsets.
struct CarMesh : PSysDesc {
    s32 vert[32];   // offset 0x20: the spring vertex each point follows
    s32 first;      // offset 0xA0
    s32 count;      // offset 0xA4
    // Each aerial sets spring stiffness to one minus flexibility and selects the mesh point for the moving end.
    CarMeshAerial aerials[4];  // offset 0xA8
    // Each aerial uses two particles, one edge and one pin. A zero count leaves aerialSys null.
    s32 nAerials;   // offset 0xC8
    // Four mesh indices for vertical wheel motion. Racing includes tire radius, while the menu subtracts its offset.
    s32 wheelPoint[4];  // offset 0xCC
    s32 nPoints;    // offset 0xDC
};

CarMesh* LoadCarMesh(const char* name);
void ReleaseCarMesh(CarMesh* mesh);

#endif
