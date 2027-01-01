// Unused: players cannot open the texture test. It needs a launch option, and the US game starts with none.
// The test would draw a flat square. The requested texture is missing from the disc, so the square would
// use the game's substitute texture. With the HOME Menu closed, pressing 1 on the first Wii Remote
// would send Back. The test would end when it reads that command.
// Talks to: app, cmdline, texture, mrender, vidsetup, joy, keybd.
#include <math.h>
#include "game/mathutil.h"
#include "game/matrixutil.h"
#include "game/common.h"
#include "game/modeltest.h"
#include "game/tvtx.h"
#include "game/mrender.h"

#include "game/joy.h"
#include "game/keybd.h"
#include "game/vidsetup.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/plainvec.h"
#include "game/moduletag.h"
#include "game/keycode.h"


// Unused: would draw two triangles forming a square one unit on each side, with the texture covering the square.
// The second and third corners would copy the first, and the fourth would copy the third. Each copy would
// then get its own position and texture coordinates. The test would check for Back after each frame and
// release the texture on exit.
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
        SetupCameraProjection(0.2f, 1000.0f, DegToRad(90.0f));
        SetRenderCamera(&view);
        TVtx v[4];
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
