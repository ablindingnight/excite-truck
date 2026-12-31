#ifndef GAME_OBSTSHAPE_H
#define GAME_OBSTSHAPE_H
#include "game/math_types.h"
#include "game/rigid.h"

class ValueNode;

// An obstacle's shape type, the index of its "type" string in trackobj.cpp's sTypes. The so_* types,
// wall, ring and static_sphere are for the SOL (static collision) only; do_ball, do_tube and corner_ball
// are dynamic obstacles.
enum ObstacleShape {
    kObstBall = 0,            // "ball"
    kObstBox1 = 1,            // "box1"
    kObstBox2 = 2,            // "box2"
    kObstWedge = 3,           // "wedge"
    kObstCone = 4,            // "cone"
    kObstBarrel = 5,          // "barrel"
    kObstWall = 6,            // "wall"
    kObstPost = 7,            // "post"
    kObstHorse = 8,           // "horse"
    kObstRing = 9,            // "ring"
    kObstPolyhedra = 10,      // "polyhedra"
    kObstBarrier = 11,        // "barrier"
    kObstWobble = 12,         // "wobble"
    kObstTube = 13,           // "tube"
    kObstSoBall = 14,         // "so_ball"
    kObstSoWall = 15,         // "so_wall"
    kObstTorch = 16,          // "torch"
    kObstDoBall = 17,         // "do_ball"
    kObstDoTube = 18,         // "do_tube"
    kObstStaticSphere = 19,   // "static_sphere"
    kObstPhysMesh = 20,       // "phys_mesh"
    kObstCornerBall = 21,     // "corner_ball"
    kObstSoTube = 22,         // "so_tube"
    kObstVoid = 23,           // "void"
    kObstShapeCount = 24
};

// The physical description of an obstacle (0x84): trackobj.cpp reads it from the object's settings, and Obstacle::Init
// gets it as its BodyDesc.
struct ObstacleDesc : RigidDesc {  // kind: 'OBST'
    ObstacleDesc(void);
    int ParseData(ValueNode* settings);
    // Placed pose sent to obstacle physics on the nonvolume branch. Init rebuilds the transform from it after waking.
    ValMatrix frame;  // offset 0x18
    // Surface ID from surf_type, default 100. Only the unused wobble case substitutes 110 in Obstacle::Init.
    s32 surface;      // offset 0x48
    // Defaults to 1. Most Obstacle::Init shapes take it as friction; the post, wobble box and mesh shapes do not.
    f32 friction;     // offset 0x4C
    s32 type;         // offset 0x50: an ObstacleShape
    // Mask 1 enables chaining, 2 selects its group. Mask 4 turns ground corners on. Mask 8 turns them off and wins.
    u32 flags;        // offset 0x54
    // Size data ReadShape reads by type: sizes in f, a polyhedra or phys_mesh file name, or a torch or corner_ball.
    union {
        f32 f[9];         // the sizes; what they mean depends on the type
        char name[0x24];  // the file of a "polyhedra" or "phys_mesh"
        struct {              // "torch": the sizes and where the fire sits
            // For a torch, dx spans both sides. The box and its corners use half of dx.
            // For a torch, dy is the full height. The upper and lower corners use dy / 2 and -dy / 2.
            // For a torch, dz is twice the Z value passed to BoxShape and CreateBoxCollisionCorners.
            f32 dx, dy, dz;
            // Torch hitOffset in local coordinates. The fire message takes its position in world coordinates.
            ValVec3 fire_offset;
        };
        struct {              // "corner_ball": the radius, the radius in height, the centre and the model file
            // a is the corner_ball radius from "rad" and the default for "y_rad".
            // b is "y_rad". FlatSphereShape is used when the radii differ by more than FLT_EPSILON.
            f32 a, b;
            // The corner_ball "offset" goes to either sphere constructor. Its contact corners come from model joints.
            ValVec3 centre;
            // The corner_ball adds a contact corner at each MRJT entry before choosing the sphere shape.
            char model[16];
        };
    } shape;          // offset 0x58
    // Create stores -1 here. The node's sol_id goes through a local to CreateWallGob. This field is never read.
    s32 solId;        // offset 0x7C
    // Placement node for path registration. The client ID falls back from path_id to dyno to an empty string.
    ValueNode* node;  // offset 0x80
};

#endif
