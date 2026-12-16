#ifndef GAME_FENCE_H
#define GAME_FENCE_H

#include "game/rvec.h"

// Physics message 6 carries a fence span (type 0) or the two ends of a trailer hitch (type 1).
struct Fence {
    s32 type;        // offset 0x0
    s32 id;          // offset 0x4
    s32 count;       // offset 0x8
    RVec3 posts[6];  // offset 0xC
};

#ifdef __cplusplus
extern "C" {
#endif

void CleanupFenceResources(void);
void DrawFences(void);
void InitializeFenceArray(void);
void UpdateFences(void);

#ifdef __cplusplus
}
#endif

#endif
