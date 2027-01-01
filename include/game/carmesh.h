#ifndef GAME_CARMESH_H
#define GAME_CARMESH_H
// Each truck mesh starts with a 224-byte header that describes the springs and the model points they move.
// All the meshes include wheel points. Some have no body springs, and some of those still have aerials.
#include "game/psys.h"

struct CarMeshAerial {
    f32 flexibility;  // offset 0x0: 1 - this is the spring's stiffness
    // Destination mesh point for the second particle of this aerial pair, transformed back into the car frame.
    s32 point;  // offset 0x4
};

// CarBody uses this particle system description to map body particles, aerials and wheels to mesh points.
// CarUIModel uses the wheel points to set bone offsets.
struct CarMesh : PSysDesc {
    s32 vert[32];   // offset 0x20: the spring vertex each point follows
    // All 40 truck meshes reserve points 1 and 2 for the camera's right and left directions.
    // The first point available for a spring-driven body part is 3, even on trucks with no such parts.
    s32 first;      // offset 0xA0
    // US meshes map zero to four body particles into draw points. Aerials and wheels have separate loops.
    s32 count;      // offset 0xA4
    // Each aerial sets spring stiffness to one minus flexibility and selects the mesh point for the moving end.
    CarMeshAerial aerials[4];  // offset 0xA8
    // Each aerial uses two particles, one edge and one pin. A zero count leaves aerialSys null.
    s32 nAerials;   // offset 0xC8
    // Four mesh indices for vertical wheel motion. Racing includes tire radius, while the menu subtracts its offset.
    s32 wheelPoint[4];  // offset 0xCC
    // The draw state gets the full mesh point count after the wheel updates, or zero without a mesh.
    s32 nPoints;    // offset 0xDC
};

CarMesh* LoadCarMesh(const char* name);
void ReleaseCarMesh(CarMesh* mesh);

#endif
