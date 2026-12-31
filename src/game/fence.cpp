// Chainlink fences: fence posts arrive as world events and are drawn as
// textured strips between the posts.
// Allocation tag "chainlink", texture fencepol.tex. Talks to: event (handler), mrender, texture.
#include "game/event.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/tvtx.h"
#include "game/fence.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/rvec.h"
#include "game/physmsg.h"

s32 gFencePoleTexture = -2;  // fence texture

Fence* gChainLinkFences;

// Stores the fence in the slot of its id (63 minus the id when its type is 1) and returns the size of the event data.
int HandleFenceEvent(const void* event_data) {
    const Fence* e = (const Fence*)event_data;
    int i;
    if (e->type != 1) {
        i = e->id;
    } else {
        i = 63 - e->id;
    }
    gChainLinkFences[i] = *e;
    return sizeof(Fence);
}

// Allocates 64 fences, loads fencepol.tex and registers the handler for event 6.
void InitializeFenceArray(void) {
    gChainLinkFences = new ("chainlink") Fence[64];
    for (int i = 0; i < 64; i++) {
        gChainLinkFences[i].count = 0;
    }
    gFencePoleTexture = LoadTextureByName("fencepol.tex", 0);
    RegisterEventHandler(HandleFenceEvent, kPhysMsgFence);
}

// FreeAllEfx removes the fence handler, releases the pole texture and frees the fence array.
void CleanupFenceResources(void) {
    EventUnInstallHandler(HandleFenceEvent);
    gxForgetTexture(gFencePoleTexture);
    gFencePoleTexture = -2;
    delete[] gChainLinkFences;
    gChainLinkFences = 0;
}

// Does nothing on the effects tick. The fence chains stay empty without fence events.
void UpdateFences(void) {}

// Draws each fence with 2 or more posts as a strip: a vertex at every post and one 0.15 above it, u growing by 1 / 5
// a post (times 1 + 6 * type), v from 0.25 * type to 0.25 above that.
void DrawFences(void) {
    BeginTexturedDrawWorld(gFencePoleTexture);
    for (int i = 0; i < 64; i++) {
        Fence* fence = &gChainLinkFences[i];
        if (fence->count > 1) {
            u16 idx[32];
            TVtx vertices[12];
            f32 v0 = 0.25f * fence->type;
            f32 len = 1.0f + (fence->type * 6);
            for (int j = 0; j < fence->count; j++) {
                int vertex = j * 2;
                f32 tu = j / 5.0f;
                vertices[vertex].pos.x = fence->posts[j].x;
                vertices[vertex].pos.y = fence->posts[j].y;
                vertices[vertex].pos.z = fence->posts[j].z;
                vertices[vertex].u = tu * len;
                vertices[vertex].v = v0;
                vertices[vertex].color = 0xFFFFFFFF;
                vertices[vertex + 1] = vertices[vertex];
                vertices[vertex + 1].pos.y += 0.15f;
                vertices[vertex + 1].v = v0 + 0.25f;
                if (j > 0) {
                    u16* triangle_indices = &idx[(j - 1) * 6];
                    int base_vertex = (j - 1) * 2;
                    triangle_indices[0] = base_vertex;
                    triangle_indices[1] = base_vertex + 2;
                    triangle_indices[2] = base_vertex + 1;
                    triangle_indices[3] = base_vertex + 1;
                    triangle_indices[4] = base_vertex + 2;
                    triangle_indices[5] = base_vertex + 3;
                }
            }
            mrDrawIndexedColorTriangles(vertices, fence->count * 2, idx, (fence->count - 1) * 6);
        }
    }
    EndTexturedDraw();
}
