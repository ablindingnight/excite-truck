// Video setup (0x802C2A48-0x802C2CAC): picks the video mode, brings up and tears down the
// graphics modules, and keeps the clear color. Names are guesses.
#include "game/common.h"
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
void InitializeRenderMatrix(void);
void SetFogColor(u32 color);
void AllocAnimStreamBuffers(void);
void fn_801E69EC(void);
void ShutdownRenderState(void);
void DeleteJointPool(void);
void ReleaseTextureCache(void);
void fn_802CF5FC(void);
void ResetGraphicsState(void);
void fn_80127468(void);
void fn_801279B8(void);
void fn_802E4C18(int x);
void SetFogRange(f32 a, f32 b, f32 c);
void InitGlareStreaks(int n);
void SetGlarePower(int i, f32 power);
void fn_802DD750(void);
void fn_802DE774(void);

}  // extern "C"

u32 gScreenWidth = 640;  // screen width
u32 gScreenHeight = 480;  // screen height
extern u8 lbl_8055CFF8;

ModuleTag lbl_8055FB88;
static const u16 lbl_8055FB90 = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055FB92 = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055FB94 = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
u32 lbl_8055FB98;
s32 gLayoutWidth;
s32 gLayoutHeight;
s32 lbl_8055FBA4;
u8 lbl_8055FBA8;
ClearColor gFogSettings;

extern "C" {

void SetBackgroundColor(f32 r, f32 g, f32 b);
int SetFogEnabled(u8 on);

void SetVideoMode(s32 mode) {
    lbl_8055FBA4 = mode;
    VidModeInfo* info = VidGetVideoModeInfo(mode);
    gScreenWidth = info->width;
    gScreenHeight = info->height;
    lbl_8055CFF8 = info->field;
    u32 stride = (info->bpp >> 3) * info->width;
    gLayoutWidth = 640;
    gLayoutHeight = 480;
    lbl_8055FB98 = stride;
}

void InitVideo(int) {
    SetVideoMode(2);
    fn_802CF5F8(VidGetVideoModeInfo(2)->x10);
    InitializeTextureList();
    lbl_8055FBA8 = 0;
    CreateJointPool();
    InitializeRenderMatrix();
    SetFogColor(0xFF00FF00);
    SetBackgroundColor(0.0f, 1.0f, 0.0f);
    SetFogEnabled(1);
    AllocAnimStreamBuffers();
}

void ShutdownVideo(void) {
    fn_801E69EC();
    ShutdownRenderState();
    DeleteJointPool();
    ReleaseTextureCache();
    fn_802CF5FC();
}

void FinishVideoFrame(void) {
    ResetGraphicsState();
    fn_80127468();
    fn_801279B8();
    fn_802E4C18(0);
}

inline void ApplyClear(double b) {
    SetFogRange(gFogSettings.r, gFogSettings.g, gFogSettings.on ? (f32)b : 0.0f);
}

void SetBackgroundColor(f32 r, f32 g, f32 b) {
    gFogSettings.r = r;
    gFogSettings.g = g;
    gFogSettings.b = b;
    ApplyClear(b);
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

void fn_802C2C60(int n) { InitGlareStreaks(n); }

void fn_802C2C64(int i, f32 power) { SetGlarePower(i, power); }

void fn_802C2C68(int, int) { fn_802DD750(); }

void fn_802C2C6C(void) { fn_802DE774(); }

}  // extern "C"
