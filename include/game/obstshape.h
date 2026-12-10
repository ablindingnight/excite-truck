#ifndef GAME_OBSTSHAPE_H
#define GAME_OBSTSHAPE_H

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

#endif
