// Video setup (0x802C2A48-0x802C2CAC): picks the video mode, brings up and tears down the
// graphics modules, and keeps the clear color. Names are guesses.
// Also the fog range, and FinishVideoFrame, which shows the frame and runs the HOME menu logic and the
// background tasks (UpdateSystemNow). Talks to: gx, mrender, texture, glare, unk_80127398, bg.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/blendpair.h"

#include "game/unkstatics16.h"

struct VidModeInfo {
    u32 width;
    u32 height;
    u32 bpp;
    u8 field;
    u8 pad[3];
    u32 x10;
};

struct ClearColor {
    f32 r;
    f32 g;
    f32 b;
    u8 on;
};

extern "C" {

VidModeInfo* VidGetVideoModeInfo(int mode);
void fn_802CF5F8(u32 x);
void InitializeTextureList(void);
void CreateJointPool(void);
void InitializeRenderer(void);
void SetFogColor(u32 color);
void AllocAnimStreamBuffers(void);
void FreeAnimStreamBuffers(void);
void ShutdownRenderState(void);
void DeleteJointPool(void);
void ReleaseTextureCache(void);
void fn_802CF5FC(void);
void ResetGraphicsState(void);
void UpdateSystemNow(void);
void fn_801279B8(void);
void fn_802E4C18(int x);
void SetFogRange(f32 a, f32 b, f32 c);
void InitGlareStreaks(int n);
void SetGlarePower(int i, f32 power);
void fn_802DD750(void);
void ClearGlareStreaks(void);

}  // extern "C"

u32 gScreenWidth = 640;  // screen width
u32 gScreenHeight = 480;  // screen height
extern u8 gCanvasDefaultFormat;

u32 gScreenStride;
s32 gLayoutWidth;
s32 gLayoutHeight;
s32 gVideoMode;
u8 lbl_8055FBA8;
ClearColor gFogSettings;

extern "C" {

void StoreAndSetFogRange(f32 r, f32 g, f32 b);
int SetFogEnabled(u8 on);

void SetVideoMode(s32 mode) {
    gVideoMode = mode;
    VidModeInfo* info = VidGetVideoModeInfo(mode);
    gScreenWidth = info->width;
    gScreenHeight = info->height;
    gCanvasDefaultFormat = info->field;
    u32 stride = (info->bpp >> 3) * info->width;
    gLayoutWidth = 640;
    gLayoutHeight = 480;
    gScreenStride = stride;
}

void InitVideo(int) {
    SetVideoMode(2);
    fn_802CF5F8(VidGetVideoModeInfo(2)->x10);
    InitializeTextureList();
    lbl_8055FBA8 = 0;
    CreateJointPool();
    InitializeRenderer();
    SetFogColor(0xFF00FF00);
    StoreAndSetFogRange(0.0f, 1.0f, 0.0f);
    SetFogEnabled(1);
    AllocAnimStreamBuffers();
}

void ShutdownVideo(void) {
    FreeAnimStreamBuffers();
    ShutdownRenderState();
    DeleteJointPool();
    ReleaseTextureCache();
    fn_802CF5FC();
}

void FinishVideoFrame(void) {
    ResetGraphicsState();
    UpdateSystemNow();
    fn_801279B8();
    fn_802E4C18(0);
}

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

int SetFogEnabled(u8 on) {
    u8 old = gFogSettings.on;
    gFogSettings.on = on;
    SetFogRange(gFogSettings.r, gFogSettings.g, gFogSettings.on ? gFogSettings.b : 0.0f);
    return old;
}

void VidInitGlare(int n) { InitGlareStreaks(n); }

void VidSetGlarePower(int i, f32 power) { SetGlarePower(i, power); }

void fn_802C2C68(int, int) { fn_802DD750(); }

void VidClearGlare(void) { ClearGlareStreaks(); }

}  // extern "C"
