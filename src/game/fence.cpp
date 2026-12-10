// Chainlink fences (0x802A0944-0x802A0D60): fence posts arrive as world events and are drawn as
// textured strips between the posts. Names are guesses apart from the allocation tag and texture.
// Allocation tag "chainlink", texture fencepol.tex. Talks to: event (handler), mrender, texture.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/rvec.h"

void* operator new[](size_t size, const char* tag);

extern "C" {
s32 LoadTextureByName(const char* name, int flags);  // load texture
void gxForgetTexture(s32 tex);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
}

// FencePost: rvec.h's RVec3.
struct FenceVtx {
    ValVec3 pos;  // offset 0x0
    u32 color;    // offset 0xC
    f32 u;        // offset 0x10
    f32 v;        // offset 0x14
};

extern "C" void fn_802C8DB8(FenceVtx* v, int nv, const u16* idx, int ni);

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

void fn_802A0B50(void) {}

void DrawFences(void) {
    BeginTexturedDrawWorld(gFencePoleTexture);
    for (int i = 0; i < 64; i++) {
        Fence* f = &gChainLinkFences[i];
        if (f->count > 1) {
            u16 idx[32];
            FenceVtx v[12];
            f32 v0 = 0.25f * f->type;
            f32 len = 1.0f + (f->type * 6);
            for (int j = 0; j < f->count; j++) {
                int vertex = j * 2;
                f32 tu = j / 5.0f;
                v[vertex].pos.x = f->posts[j].x;
                v[vertex].pos.y = f->posts[j].y;
                v[vertex].pos.z = f->posts[j].z;
                v[vertex].u = tu * len;
                v[vertex].v = v0;
                v[vertex].color = 0xFFFFFFFF;
                v[vertex + 1] = v[vertex];
                v[vertex + 1].pos.y += 0.15f;
                v[vertex + 1].v = (0.25f + v0);
                if (j > 0) {
                    u16* q = &idx[(j - 1) * 6];
                    int b = (j - 1) * 2;
                    q[0] = b;
                    q[1] = b + 2;
                    q[2] = b + 1;
                    q[3] = b + 1;
                    q[4] = b + 2;
                    q[5] = b + 3;
                }
            }
            fn_802C8DB8(v, f->count * 2, idx, (f->count - 1) * 6);
        }
    }
    EndTexturedDraw();
}

}  // extern "C"
