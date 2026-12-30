#ifndef GAME_FENCE_H
#define GAME_FENCE_H
// fence.cpp draws both fence spans from obstacles.cpp and trailer hitches from trailer.cpp.
// Both send a Fence record in physics message 6.

#include "game/rvec.h"

// Physics message 6 carries a fence span (type 0) or the two ends of a trailer hitch (type 1).
struct Fence {
    // Ropes use 0 and trailers use 1. Type 1 stores at 63 minus the ID. Type also sets the texture offset and repeat.
    s32 type;        // offset 0x0
    // Ordinary posts use id directly. The unused type 1 trailer event would use slot 63 minus the car index.
    s32 id;          // offset 0x4
    // Number of posts. Drawing needs at least two and submits two vertices per post and six indices per gap.
    s32 count;       // offset 0x8
    // Never filled in the US game: no wobble posts or trailers. Each point would start a vertex pair 0.15 high.
    RVec3 posts[6];  // offset 0xC
};

void InitializeFenceArray(void);
void CleanupFenceResources(void);
void UpdateFences(void);
void DrawFences(void);

#endif
