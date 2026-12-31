#ifndef GAME_VIDSETUP_H
#define GAME_VIDSETUP_H
// vidsetup.cpp's functions that other files call, as it defines them.
#include "game/common.h"

// A video mode (vidmode.cpp's table).
struct VideoModeInfo {
    // Startup selects mode 2. Its 640 pixels at 16 bits each give a 1280-byte screen stride.
    s32 width;         // offset 0x0
    s32 height;        // offset 0x4
    u32 bpp;           // offset 0x8
    u8 canvas_format;  // offset 0xC
    s32 index;         // offset 0x10
    u32 magic;         // offset 0x14
};

void InitVideo(int unused);
void ShutdownVideo(void);
void FinishVideoFrame(void);
void StoreAndSetFogRange(f32 r, f32 g, f32 b);
void GetFogRange(f32* r, f32* g, f32* b);
int SetFogEnabled(int on);
void VidInitGlare(int n);
void VidSetGlarePower(int i, f32 power);
void VidClearGlare(void);

extern s32 gLayoutWidth;
extern s32 gLayoutHeight;
extern s32 gScreenWidth;
extern s32 gScreenHeight;

#endif
