// Chainlink fences (0x802A0944-0x802A0D60): fence posts arrive as world events and are drawn as
// textured strips between the posts. Names are guesses apart from the allocation tag and texture.
// Allocation tag "chainlink", texture fencepol.tex. Talks to: event (handler), mrender, texture.
#include "game/common.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/rvec.h"

void* operator new[](size_t size, const char* tag);


// FencePost: rvec.h's RVec3.
struct FenceVtx {
    ValVec3 pos;  // offset 0x0
    u32 color;    // offset 0xC
    f32 u;        // offset 0x10
    f32 v;        // offset 0x14
};


struct Fence {
    s32 type;            // offset 0x0
    s32 id;              // offset 0x4
    s32 count;           // offset 0x8
    RVec3 posts[6];  // offset 0xC
};

typedef int (*EventHandler)(const Fence* e);

extern "C" {
void RegisterEventHandler(EventHandler h, u8 type);
void EventUnInstallHandler(EventHandler h);
}

s32 gFencePoleTexture = -2;  // fence texture

Fence* gChainLinkFences;

extern "C" {

int HandleFenceEvent(const Fence* e) {
    int i;
    if (e->type != 1) {
        i = e->id;
    } else {
        i = 63 - e->id;
    }
    gChainLinkFences[i] = *e;
    return sizeof(Fence);
}

void InitializeFenceArray(void) {
    gChainLinkFences = new ("chainlink") Fence[64];
    for (int i = 0; i < 64; i++) {
        gChainLinkFences[i].count = 0;
    }
    gFencePoleTexture = LoadTextureByName("fencepol.tex", 0);
    RegisterEventHandler(HandleFenceEvent, 6);
}

void CleanupFenceResources(void) {
    EventUnInstallHandler(HandleFenceEvent);
    gxForgetTexture(gFencePoleTexture);
    gFencePoleTexture = -2;
    delete[] gChainLinkFences;
    gChainLinkFences = 0;
}

void UpdateFences(void) {}

void DrawFences(void) {
    BeginTexturedDrawWorld(gFencePoleTexture);
    for (int i = 0; i < 64; i++) {
        Fence* fence = &gChainLinkFences[i];
        if (fence->count > 1) {
            u16 idx[32];
            FenceVtx vertices[12];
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
                vertices[vertex + 1].v = (0.25f + v0);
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

}  // extern "C"
