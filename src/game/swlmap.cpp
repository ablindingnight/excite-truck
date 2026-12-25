// The "swlmap" top-down map texture: loads swlmap.tex, or makes a 512x512 render target to draw it
// into. Called by: gmat, groundvis, objplace, tree, world, xlobj.
#include "game/common.h"
#include "game/mgroup.h"
#include "game/vidsetup.h"
#include "game/mrender.h"
#include "game/res.h"
#include "game/swlmap.h"
#include "game/texture.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/mathutil.h"
#include "game/mapcell.h"

s32 gSwlMapTarget;  // render target
s32 gSwlMapTexture;  // loaded texture
// Computed at startup, as in the game.
const f32 kMapWorldSize = 1024.0f * kMapCellSize;


// Loads swlmap.tex when it exists; otherwise makes a 512 by 512 render target to draw the map into.
void LoadSwlMapTexture(void) {
    const char* name = "swlmap.tex";
    s32 tex;
    if (ResourceExists(name)) {
        tex = LoadTextureByName(name, 0);
    } else {
        tex = -2;
    }
    gSwlMapTexture = tex;
    gSwlMapTarget = tex == -2 ? CreateRenderTargetTexture(0x200, 0x200, 0, 1) : -2;
}

// Only when there is no swlmap.tex: draws the morph groups into the render target from above (camera looking straight
// down, 90 degree projection, fog off) over a 0xFF00FF00 background.
void RenderSwlMap(void) {
    ValMatrix cam;
    if (gSwlMapTexture == -2) {
        BeginRenderTarget(gSwlMapTarget);
        SetRenderToTexture(gSwlMapTarget, 0);
        f32 scale = kMapWorldSize / 512.0f;
        cam.pos.x = 0.0f;
        cam.pos.y = 512.0f * scale / 2;
        cam.pos.z = 0.0f;
        cam.rot.x.x = 1.0f;
        cam.rot.x.y = 0.0f;
        cam.rot.x.z = 0.0f;
        cam.rot.y.x = 0.0f;
        cam.rot.y.y = 0.0f;
        cam.rot.y.z = -1.0f;
        cam.rot.z.x = 0.0f;
        cam.rot.z.y = -1.0f;
        cam.rot.z.z = 0.0f;
        SetRenderCamera(&cam);
        SetRenderViewport(0, 0, 0x200, 0x200);
        SetupCameraProjection(1.0f, 100.0f + cam.pos.y, DegToRad(90.0f));
        SetRenderClearColor(0xFF00FF00);
        ClearRenderScreen(-1);
        int old = SetFogEnabled(0);
        DrawMorphGroups();
        SetFogEnabled(old);
        SetRenderToTexture(-1, 0);
    }
}

// Destroys the render target gSwlMapTarget and forgets gSwlMapTexture, each only if not -2, then sets it to -2.
void FreeSwlMap(void) {
    if (gSwlMapTarget != -2) {
        DestroyTextureEntry(gSwlMapTarget);
        gSwlMapTarget = -2;
    }
    if (gSwlMapTexture != -2) {
        gxForgetTexture(gSwlMapTexture);
        gSwlMapTexture = -2;
    }
}

// The loaded texture, else the render target.
s32 GetSwlMapTexture(void) {
    if (gSwlMapTexture != -2) {
        return gSwlMapTexture;
    }
    return gSwlMapTarget;
}
