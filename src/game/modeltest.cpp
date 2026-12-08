// Model test screen (0x8024BE04-0x8024C070): the debug model viewer ("ModelTest!"). Names are guesses
// apart from the strings.
#include "game/common.h"

extern "C" {
s32 LoadTextureByName(const char* name, int flags);  // load texture
void gxForgetTexture(s32 tex);
void DebugPrint(const char* fmt, ...);
void BeginRenderFrame(void);
void SetRenderViewport(int x, int y, int w, int h);
void SetRenderClearColor(u32 color);
void ClearRenderScreen(int mode);
void SetupCameraProjection(f32 near, f32 far, f32 fov);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
void FinishRenderFrame(void);
void FinishVideoFrame(void);
void UpdateMenuJoyPads(void);
int IsKeyWaiting(void);
int HandleScreenshotInput(void);
extern s32 gScreenWidth;
extern s32 gScreenHeight;
}

struct MTVec : ValVec3 {
    MTVec(void) {}
    MTVec(f32 ax, f32 ay, f32 az) {
        x = ax;
        y = ay;
        z = az;
    }
};

struct MTVtx {
    MTVec pos;   // offset 0x0
    u32 color;   // offset 0xC
    f32 u, v;    // offset 0x10
};

struct MTMtx {
    void SetView(f32 dist) {
        basis[0].x = 1.0f;
        basis[0].y = 0.0f;
        basis[0].z = 0.0f;
        basis[1].x = 0.0f;
        basis[1].y = 1.0f;
        basis[1].z = 0.0f;
        basis[2].x = 0.0f;
        basis[2].y = 0.0f;
        basis[2].z = 1.0f;
        origin.x = 0.0f;
        origin.y = 0.0f;
        origin.z = 0.0f;
        origin.z -= dist;
    }
    MTVec basis[3];
    MTVec origin;
};

extern "C" {
void SetRenderCamera(MTMtx* m);
void fn_802C8DB8(MTVtx* v, int nv, const u16* idx, int ni);
}

// Builds the view matrix in m and hands it back (0 for no matrix).
/* Helper name unproven: the guard is what retail shows. Its result has two definitions (0 or m), so the pointer
   stays a variable set at the top of the loop body and its address is hoisted behind the index table address;
   &view assigned to a local is propagated away or scheduled a slot early (FACTS 2026-11-17 14:00). */
static inline MTMtx* ViewAt(MTMtx* m, f32 dist) {
    if (!m) {
        return 0;
    }
    m->SetView(dist);
    return m;
}

ModuleTag lbl_8055F2A0;

extern "C" {

// The model/texture test viewer: draws leather.tex on a unit quad until ESC is pressed.
// Each vertex starts as a copy of an earlier one (v[1] = v[0], v[2] = v[0], v[3] = v[2]: retail's lfd/stfd pair
// + word moves of the position), then takes its own position and u/v; the MTVec temporaries stay on the stack.
void RunModelTextureViewer(void) {
    DebugPrint("ModelTest!");
    s32 tex = LoadTextureByName("leather.tex", 0);
    for (u32 frame = 0;; frame++) {
        MTMtx view;
        MTMtx* vp = ViewAt(&view, 10.0f);
        BeginRenderFrame();
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        SetRenderClearColor(0xFF7F7F7F);
        ClearRenderScreen(3);
        SetupCameraProjection(0.2f, 1000.0f, 1.5707964f);
        SetRenderCamera(vp);
        MTVtx v[4];
        v[0].u = 0.0f;
        v[0].v = 0.0f;
        v[0].color = 0xFFFFFFFF;
        v[0].pos = MTVec(0.0f, 0.0f, 0.0f);
        v[1] = v[0];
        v[1].pos = MTVec(1.0f, 0.0f, 0.0f);
        v[1].u = 1.0f;
        v[2] = v[0];
        v[2].pos = MTVec(0.0f, 1.0f, 0.0f);
        v[2].v = 1.0f;
        v[3] = v[2];
        v[3].pos = MTVec(1.0f, 1.0f, 0.0f);
        v[3].u = 1.0f;
        const u16 idx[6] = {0, 1, 2, 1, 3, 2};
        BeginTexturedDrawWorld(tex);
        fn_802C8DB8(v, 4, idx, 6);
        EndTexturedDraw();
        FinishRenderFrame();
        FinishVideoFrame();
        if ((frame & 0x3F) == 0) {
            DebugPrint("frame %08x", frame);
        }
        UpdateMenuJoyPads();
        if (IsKeyWaiting() && (u16)HandleScreenshotInput() == 0x1B) {
            break;
        }
    }
    gxForgetTexture(tex);
    DebugPrint("-ModelTest");
}

}  // extern "C"
