// Video setup: picks the video mode, brings up and tears down the
// graphics modules, and keeps the clear color. Names are guesses.
// Also the fog range, and FinishVideoFrame, which shows the frame and runs the HOME menu logic and the
// background tasks (UpdateSystemNow). Talks to: gx, mrender, texture, glare, unk_80127398, bg.
#include "game/prof.h"
#include "game/joint.h"
#include "game/common.h"
#include "game/vidsetup.h"
#include "game/gxcanvas.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include "game/blendpair.h"

#include "game/unkstatics16.h"
#include "game/gx.h"
#include "game/texture.h"
#include "game/unk_80127398.h"
#include "game/vmem.h"

struct ClearColor {
    f32 r;
    f32 g;
    f32 b;
    u8 on;
};

extern "C" {

VideoModeInfo* VidGetVideoModeInfo(int mode);
void AllocAnimStreamBuffers(void);
void FreeAnimStreamBuffers(void);
void InitGlareStreaks(int n);
void SetGlarePower(int i, f32 power);
void SetGlareForJumpCam(void);
void ClearGlareStreaks(void);

}  // extern "C"

s32 gScreenWidth = 640;  // screen width
s32 gScreenHeight = 480;  // screen height

u32 gScreenStride;
s32 gLayoutWidth;
s32 gLayoutHeight;
s32 gVideoMode;
u8 lbl_8055FBA8;
ClearColor gFogSettings;

extern "C" {


// Stores the mode and takes the screen size, canvas format and row stride (bytes a pixel times width) from its info;
// the layout size is set to 640 by 480 on every call.
void SetVideoMode(s32 mode) {
    gVideoMode = mode;
    VideoModeInfo* info = VidGetVideoModeInfo(mode);
    gScreenWidth = info->width;
    gScreenHeight = info->height;
    gCanvasDefaultFormat.fmt = info->canvas_format;
    u32 stride = (info->bpp >> 3) * info->width;
    gLayoutWidth = 640;
    gLayoutHeight = 480;
    gScreenStride = stride;
}

// Sets video mode 2 and the GX video mode index, then brings up the texture list, joint pool and renderer, sets the
// fog colour 0xFF00FF00, fog range (0, 1, 0) and fog on, and allocates the animation stream buffers.
void InitVideo(int unused) {
    SetVideoMode(2);
    SetGxVideoModeIndex(VidGetVideoModeInfo(2)->index);
    InitializeTextureList();
    lbl_8055FBA8 = 0;
    CreateJointPool();
    InitializeRenderer();
    SetFogColor(0xFF00FF00);
    StoreAndSetFogRange(0.0f, 1.0f, 0.0f);
    SetFogEnabled(1);
    AllocAnimStreamBuffers();
}

// Frees the animation stream buffers, render state, joint pool and texture cache, and shuts down the GX video.
void ShutdownVideo(void) {
    FreeAnimStreamBuffers();
    ShutdownRenderState();
    DeleteJointPool();
    ReleaseTextureCache();
    ShutdownGxVideo();
}

void FinishVideoFrame(void) {
    ResetGraphicsState();
    UpdateSystemNow();
    ProfAdvanceRenderFrame();
    fn_802E4C18(0);
}

// Keeps the values and sets the fog range; the third value is used only while fog is on (else 0).
void StoreAndSetFogRange(f32 r, f32 g, f32 b) {
    gFogSettings.r = r;
    gFogSettings.g = g;
    gFogSettings.b = b;
    SetFogRange(gFogSettings.r, gFogSettings.g, gFogSettings.on ? gFogSettings.b : 0.0f);
}

void GetFogRange(f32* r, f32* g, f32* b) {
    if (r) {
        *r = gFogSettings.r;
    }
    if (g) {
        *g = gFogSettings.g;
    }
    if (b) {
        *b = gFogSettings.b;
    }
}

// Turns fog on or off (re-applying the range) and returns the old setting.
int SetFogEnabled(int on) {
    u8 old = gFogSettings.on;
    gFogSettings.on = on;
    SetFogRange(gFogSettings.r, gFogSettings.g, gFogSettings.on ? gFogSettings.b : 0.0f);
    return old;
}

void VidInitGlare(int n) { InitGlareStreaks(n); }

void VidSetGlarePower(int i, f32 power) { SetGlarePower(i, power); }

void SetJumpCamGlare(int, int) { SetGlareForJumpCam(); }

void VidClearGlare(void) { ClearGlareStreaks(); }

}  // extern "C"
