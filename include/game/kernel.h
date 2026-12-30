#ifndef GAME_KERNEL_H
#define GAME_KERNEL_H

// kernel.cpp's functions that other files call, as it defines them.
#include "game/common.h"
#include "game/bink.h"
#include <revolution/GX/GXTexture.h>

// Texture objects of one frame: luma, Cr, Cb and alpha.
struct VidTexSet {
    GXTexObj y;   // offset 0x0
    GXTexObj cr;  // offset 0x20
    GXTexObj cb;  // offset 0x40
    GXTexObj a;   // offset 0x60
};

// BinkMovie keeps its frame buffers, texture sets and busy flags here.
struct Video {
    // Per-frame plane textures. Drawing binds Y, Cr and Cb to maps 0, 3 and 4 and adds the alpha map when requested.
    VidTexSet tex[2];   // offset 0x0
    BinkFrameBuffers8011 info;  // offset 0x100
    // Base address for freeing the video frames and offset textures. The first plane may start past this address.
    void* mem;          // offset 0x178
    u32 frameSize;      // offset 0x17C
    // Luma offset texture width in padded eight-pixel columns and height in rows. They scale the Y plane lookup.
    u32 lumaOffsetTexSize[2];    // offset 0x180
    // Chroma offset texture width in padded eight-pixel columns and height in rows. The lookup uses cWidth and cHeight.
    u32 chromaOffsetTexSize[2];  // offset 0x188
    GXTexObj lumaOffsetTex;      // offset 0x190
    GXTexObj chromaOffsetTex;    // offset 0x1B0
    // Set by DrawVideoFrame, cleared by ClearNextVideoBusy; nothing waits on them.
    s32 busy[2];        // offset 0x1D0
};

#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char VideoSize1D8[sizeof(Video) == 0x1D8 ? 1 : -1];
#endif

// GetCurrentDate fills these calendar fields, including a one-based month, weekday and milliseconds.
struct KDate {
    u16 year;   // offset 0x0
    u16 month;  // offset 0x2
    // Calendar day of the month. The attract movie seed uses this value times 43200.
    u16 day;    // offset 0x4
    // Calendar hour. The attract movie seed combines hour times 3600 with seconds using XOR.
    u16 hour;   // offset 0x6
    u16 min;    // offset 0x8
    u16 sec;    // offset 0xA
    s32 msec;   // offset 0xC
    s32 wday;   // offset 0x10
};

void FreeVideoMemory(Video* video);
int AllocateVideoFrames(Video* video);
void DrawVideoFrame(Video* video, u32 w, u32 h, f32 x, f32 y, f32 sx, f32 sy, f32 alpha);
void StoreVideoFrame(Video* video);
void ClearNextVideoBusy(Video* video);
s32 GetMilliseconds(void);
s64 GetMicroseconds(void);
void GetCurrentDate(KDate* date);
void BusyWaitMilliseconds(int ms);
void RegisterResetCallback(int (*cb)(int phase, int mode), const char* name);
void ResetSystem(int mode);
void PlatExitProcess(int code);

#endif
