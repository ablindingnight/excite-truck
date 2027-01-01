// Prepares to draw ropes between fence posts and low hitches between trucks and trailers.
// The game makes room for 64 strips, but the list stays empty. No track uses wobbling posts.
// Only linked posts of that kind would send rope positions. Only a trailer with a low hitch would send
// the two hitch positions, and no race has trailers. The drawing pass runs but has no strips to draw.
// Race effects cleanup frees the list.
// Talks to: efxman, event, obstacles, trailer, texture, mrender.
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

// Unused: would store ropes from the start of the list by post number and hitches from the end
// by truck number. The game would then report the size of one message in bytes.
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

// Starts with 64 empty entries and listens for rope and hitch positions. The requested fencepol.tex is missing,
// so the texture loader tries badtex.tex instead.
void InitializeFenceArray(void) {
    gChainLinkFences = new ("chainlink") Fence[64];
    for (int i = 0; i < 64; i++) {
        gChainLinkFences[i].count = 0;
    }
    gFencePoleTexture = LoadTextureByName("fencepol.tex", 0);
    RegisterEventHandler(HandleFenceEvent, kPhysMsgFence);
}

// Stops listening, releases the texture and frees the list.
void CleanupFenceResources(void) {
    EventUnInstallHandler(HandleFenceEvent);
    gxForgetTexture(gFencePoleTexture);
    gFencePoleTexture = -2;
    delete[] gChainLinkFences;
    gChainLinkFences = 0;
}

// Runs but does nothing: the update is empty.
void UpdateFences(void) {}

// Runs but does nothing: no strip has the two points needed to draw. Each strip would rise 0.15 world units.
// A rope would use the first quarter of the texture height and one fifth of its width per gap between points.
// A low hitch would use the next quarter and seven fifths of the texture width between its two ends.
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
