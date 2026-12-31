#ifndef GAME_VIDSETUP_H
#define GAME_VIDSETUP_H
// vidsetup.cpp's functions that other files call, as it defines them.
#include "game/common.h"

// A video mode (vidmode.cpp's table).
struct VideoModeInfo {
    // Startup selects mode 2. Its 640 pixels at 16 bits each give a 1280-byte screen stride.
    s32 width;         // offset 0x0
    // Mode 2 sets a height of 480. Screen viewports scale it to 448 lines. Texture targets skip that step.
    s32 height;        // offset 0x4
    // Mode 2 uses 16 bits per pixel. Converting to bytes before multiplying by 640 gives a 1280-byte screen stride.
    u32 bpp;           // offset 0x8
    // Mode 2 supplies format 4 for new canvases. Their buffers use two bytes per pixel.
    u8 canvas_format;  // offset 0xC
    // Video setup passes the third row's zero to an empty GX setter. The row itself is selected by mode 2.
    s32 index;         // offset 0x10
    // 0x000F1CCE in all seven modes (vidmode.cpp's gVideoModes, DUMP_DATA); nothing reads it.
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
