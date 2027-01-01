// Draws an overhead picture of the track that the game uses to color the ground, trees and other scenery.
// The game redraws this 512 by 512 pixel picture once per frame before drawing the race views.
// Both split-screen views use the same picture.
// The game temporarily turns fog off to draw the base map and blend in overlays where the terrain changes.
// Unused: a ready-made swlmap.tex would replace this drawing. No shipped track supplies one.
// Talks to: world, mgroup, texture, mrender, gmat, tree, objplace, xlobj.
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


// Reserve space for the overhead picture the game redraws each frame.
// Unused: a track with swlmap.tex would supply the picture instead.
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

// Look straight down with a 90-degree field of view and start with a green background.
// Turn fog off, draw the base map and blend in any active terrain changes, then restore the previous fog setting.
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

// Release the overhead picture when the track closes.
// Unused: if the track supplied the picture, the game would release that copy instead.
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

// Return the texture for drawing the scenery.
s32 GetSwlMapTexture(void) {
    if (gSwlMapTexture != -2) {
        return gSwlMapTexture;
    }
    return gSwlMapTarget;
}
