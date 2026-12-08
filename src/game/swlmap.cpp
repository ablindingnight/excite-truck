// The "swlmap" top-down map texture (0x802C26F0-0x802C2914): loads swlmap.tex, or makes a
// 512x512 render target to draw it into. Names are guesses.
#include "game/common.h"
#include "game/mathutil.h"

extern "C" {

int ResourceExists(const char* name);
s32 LoadTextureByName(const char* name, int flags);  // load texture
int CreateRenderTargetTexture(int w, int h, int a, int b);
void fn_802CB274(int rt);
void fn_802C9294(int rt, int unk);
void SetRenderCamera(ValMatrix* cam);
void SetRenderViewport(int x, int y, int w, int h);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void SetRenderClearColor(u32 color);
void ClearRenderScreen(int unk);
int SetFogEnabled(int on);
void DrawMorphGroups(void);
void DestroyTextureEntry(int rt);
void gxForgetTexture(s32 tex);

}  // extern "C"

const f32 lbl_80564EB0 = 2;

ModuleTag lbl_8055FB60;
static inline u32 DefaultMapFlags(void) { return 0xFFFF0000u; }
const u32 lbl_8055FB68 = DefaultMapFlags();
s32 gSwlMapTarget;  // render target
s32 gSwlMapTexture;  // loaded texture
// Computed at startup: MWCC does not fold a whole-number f32 constant.
const f32 lbl_8055FB74 = 1024.0f * lbl_80564EB0;

static const f32 MapTexelSize[] = { 1.0f / 512.0f };

extern "C" {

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

void RenderSwlMap(void) {
    ValMatrix cam;
    if (gSwlMapTexture == -2) {
        fn_802CB274(gSwlMapTarget);
        fn_802C9294(gSwlMapTarget, 0);
        cam.origin.x = 0.0f;
        cam.origin.y = 512.0f * (lbl_8055FB74 * MapTexelSize[0]) / 2;
        cam.origin.z = 0.0f;
        cam.basis[0].x = 1.0f;
        cam.basis[0].y = 0.0f;
        cam.basis[0].z = 0.0f;
        cam.basis[1].x = 0.0f;
        cam.basis[1].y = 0.0f;
        cam.basis[1].z = -1.0f;
        cam.basis[2].x = 0.0f;
        cam.basis[2].y = -1.0f;
        cam.basis[2].z = 0.0f;
        SetRenderCamera(&cam);
        SetRenderViewport(0, 0, 0x200, 0x200);
        SetupCameraProjection(1.0f, 100.0f + cam.origin.y, DegToRad(90.0f));
        SetRenderClearColor(0xFF00FF00);
        ClearRenderScreen(-1);
        int old = SetFogEnabled(0);
        DrawMorphGroups();
        SetFogEnabled(old);
        fn_802C9294(-1, 0);
    }
}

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

s32 GetSwlMapTexture(void) {
    if (gSwlMapTexture != -2) {
        return gSwlMapTexture;
    }
    return gSwlMapTarget;
}

}  // extern "C"
