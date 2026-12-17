#ifndef GAME_KERNEL_H
#define GAME_KERNEL_H

// kernel.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include <revolution/GX/GXTexture.h>

struct VidTexSet {
    GXTexObj y;  // offset 0x0
    GXTexObj u;  // offset 0x20
    GXTexObj v;  // offset 0x40
    GXTexObj a;  // offset 0x60
};

struct VidPlane {
    s32 on;     // offset 0x0
    void* buf;  // offset 0x4
    u32 width;  // offset 0x8
};

struct VidFrame {
    VidPlane y;  // offset 0x0
    VidPlane u;  // offset 0xC
    VidPlane v;  // offset 0x18
    VidPlane a;  // offset 0x24
};

struct VidInfo {
    s32 count;       // offset 0x0
    u32 width;       // offset 0x4
    u32 height;      // offset 0x8
    u32 cwidth;      // offset 0xC
    u32 cheight;     // offset 0x10
    s32 cur;         // offset 0x14
    VidFrame frames[2];  // offset 0x18
};

struct Video {
    VidTexSet tex[2];   // offset 0x0
    VidInfo info;       // offset 0x100
    void* mem;          // offset 0x178
    u32 frameSize;      // offset 0x17C
    u32 rampW[2];       // offset 0x180
    u32 rampW2[2];      // offset 0x188
    GXTexObj ramp1;     // offset 0x190
    GXTexObj ramp2;     // offset 0x1B0
    s32 busy[2];        // offset 0x1D0
};

typedef char VideoSize1D8[sizeof(Video) == 0x1D8 ? 1 : -1];

struct KDate {
    u16 year;   // offset 0x0
    u16 month;  // offset 0x2
    u16 day;    // offset 0x4
    u16 hour;   // offset 0x6
    u16 min;    // offset 0x8
    u16 sec;    // offset 0xA
    s32 msec;   // offset 0xC
    s32 wday;   // offset 0x10
};


#ifdef __cplusplus
extern "C" {
#endif

void GetCurrentDate(KDate* date);
s32 GetMilliseconds(void);
s64 GetMicroseconds(void);
void BusyWaitMilliseconds(int ms);
void ResetSystem(int mode);

#ifdef __cplusplus
}
#endif

extern "C" void RegisterResetCallback(int (*cb)(int phase, int mode), const char* name);

#ifdef __cplusplus
extern "C" {
#endif
int AllocateVideoFrames(Video* video);
void ClearNextVideoBusy(Video* video);
void DrawVideoFrame(Video* video, u32 w, u32 h, f32 x, f32 y, f32 sx, f32 sy, f32 alpha);
void FlushVideoLumaPlane(Video* video);
void FreeVideoMemory(Video* video);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void PlatExitProcess(int code);
#ifdef __cplusplus
}
#endif

#endif
