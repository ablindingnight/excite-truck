// Model test screen (0x8024BE04-0x8024C070): the debug model viewer ("ModelTest!"). Names are guesses
// apart from the strings.
// Also a texture viewer; AppMain starts it when OptModelTest is set (-model_test).
// Talks to: mrender, texture, keybd, joy, vidsetup.
#include "game/matrixutil.h"
#include "game/common.h"
#include "game/mrender.h"

#include "game/joy.h"
#include "game/keybd.h"
#include "game/vidsetup.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/plainvec.h"
#include "game/moduletag.h"
#include "game/keycode.h"

extern "C" {
extern s32 gScreenWidth;
extern s32 gScreenHeight;
}


struct MTVtx {
    ValV3 pos;   // offset 0x0
    u32 color;   // offset 0xC
    f32 u, v;    // offset 0x10
};

extern "C" {

// The model/texture test viewer: draws leather.tex on a unit quad until ESC is pressed.
// Each vertex starts as a copy of an earlier one (v[1] = v[0], v[2] = v[0], v[3] = v[2]: retail's lfd/stfd pair
// + word moves of the position), then takes its own position and u/v; the ValV3 temporaries stay on the stack.
void RunModelTextureViewer(void) {
    DebugPrint("ModelTest!");
    s32 tex = LoadTextureByName("leather.tex", 0);
    for (u32 frame = 0;; frame++) {
        ValMatrix view;
        view.rot.Identity();
        view.pos.Set(0.0f, 0.0f, 0.0f);
        view.pos.z -= 10.0f;
        BeginRenderFrame();
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        SetRenderClearColor(0xFF7F7F7F);
        ClearRenderScreen(3);
        SetupCameraProjection(0.2f, 1000.0f, 1.5707964f);
        SetRenderCamera(&view);
        MTVtx v[4];
        v[0].u = 0.0f;
        v[0].v = 0.0f;
        v[0].color = 0xFFFFFFFF;
        v[0].pos = ValV3(0.0f, 0.0f, 0.0f);
        v[1] = v[0];
        v[1].pos = ValV3(1.0f, 0.0f, 0.0f);
        v[1].u = 1.0f;
        v[2] = v[0];
        v[2].pos = ValV3(0.0f, 1.0f, 0.0f);
        v[2].v = 1.0f;
        v[3] = v[2];
        v[3].pos = ValV3(1.0f, 1.0f, 0.0f);
        v[3].u = 1.0f;
        const u16 idx[6] = {0, 1, 2, 1, 3, 2};
        BeginTexturedDrawWorld(tex);
        mrDrawIndexedColorTriangles(v, 4, idx, 6);
        EndTexturedDraw();
        FinishRenderFrame();
        FinishVideoFrame();
        if ((frame & 0x3F) == 0) {
            DebugPrint("frame %08x", frame);
        }
        UpdateMenuJoyPads();
        if (IsKeyWaiting() && (u16)ReadKey() == kKeyEscape) {
            break;
        }
    }
    gxForgetTexture(tex);
    DebugPrint("-ModelTest");
}

}  // extern "C"
