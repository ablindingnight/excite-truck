// Video setup: picks the video mode, brings up and tears down the
// graphics modules, and keeps the clear color.
// Also the fog range, and FinishVideoFrame, which shows the frame and runs the HOME menu logic and the
// background tasks (UpdateSystemNow). Talks to: gx, mrender, texture, glare, sysupdate, bg.
#include "game/prof.h"
#include "game/joint.h"
#include "game/common.h"
#include "game/vidsetup.h"
#include "game/gxcanvas.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/glare.h"
#include "game/animstream.h"

#include "game/unkstatics16.h"
#include "game/gx.h"
#include "game/texture.h"
#include "game/sysupdate.h"
#include "game/vmem.h"
#include "game/vidmode.h"

struct ClearColor {
    // Fog start (not red), passed to SetFogRange.
    f32 r;
    // Fog end (not green).
    f32 g;
    // Fog depth (not blue); SetFogRange gets 0 instead while fog is off.
    f32 b;
    // Fog on; SetFogEnabled sets it and returns the old value.
    u8 on;
};


s32 gScreenWidth = 640;  // screen width
s32 gScreenHeight = 480;  // screen height

u32 gScreenStride;
s32 gLayoutWidth;
s32 gLayoutHeight;
s32 gVideoMode;
u8 lbl_8055FBA8;  // written, never read
ClearColor gFogSettings;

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

// Frees the animation stream buffers, render state, joint pool and texture list, and shuts down the GX video.
void ShutdownVideo(void) {
    FreeAnimStreamBuffers();
    ShutdownRenderState();
    DeleteJointPool();
    ReleaseTextureList();
    ShutdownGxVideo();
}

// Copies the display to the next frame buffer, resets graphics state, updates the system and advances profiling.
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

// Copies the stored fog range values (as kept by StoreAndSetFogRange) into r, g and b, skipping any that is null.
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

// Sets up n glare streak sets (InitGlareStreaks); WorldBeginCommon (1) and UpdateWorld (one per view) call it.
void VidInitGlare(int n) { InitGlareStreaks(n); }

// Sets view i's glare power (SetGlarePower); DrawWorldView calls it for each drawn view.
void VidSetGlarePower(int i, f32 power) { SetGlarePower(i, power); }

// Ignores both arguments and calls the empty SetGlareForJumpCam, so does nothing; the jump camera calls it.
void SetJumpCamGlare(int, int) { SetGlareForJumpCam(); }

// Clears the glare streaks (ClearGlareStreaks); WorldEndCommon calls it.
void VidClearGlare(void) { ClearGlareStreaks(); }
