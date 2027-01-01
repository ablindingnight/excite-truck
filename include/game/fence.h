#ifndef GAME_FENCE_H
#define GAME_FENCE_H
// Unused: the game would use these points to draw a fence rope or trailer hitch.

#include "game/rvec.h"

// Unused: a rope would send points along its length. Only a trailer with a low hitch would send both hitch ends.
struct Fence {
    // Unused: the choice of rope or hitch would set the texture band and how much of its width to use.
    s32 type;        // offset 0x0
    // Unused: the post number would count from the start of the list, the towing truck number from the end.
    s32 id;          // offset 0x4
    // Unused: would count the points along the strip. Each pair of neighbours would make two triangles.
    s32 count;       // offset 0x8
    // Unused: each point would mark the lower end of a vertical edge 0.15 world units high.
    RVec3 posts[6];  // offset 0xC
};

void InitializeFenceArray(void);
void CleanupFenceResources(void);
void UpdateFences(void);
void DrawFences(void);

#endif
