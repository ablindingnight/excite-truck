// Bink movie playback and audio memory.
#ifndef GAME_BINK_H
#define GAME_BINK_H

#include <types.h>

// One video plane buffer request.
typedef struct BinkPlane8011 {
    s32 wanted;  // Requests storage for this plane in BinkOpen or AllocateVideoFrames.
    void *buffer;  // ExpandPlane writes the current buffer and takes the old buffer as its previous plane.
    u32 pitch;  // Bytes between rows. BinkOpen rounds the chroma pitch up to a multiple of 16.
} BinkPlane8011;

// Frame buffer layout filled in by BinkGetFrameBuffersInfo.
typedef struct BinkFrameBuffers8011 {
    s32 count;      // frames (1 or 2)
    u32 width;      // 0x04 luma width/height
    // Luma (and alpha) plane height: the movie's height rounded up to a multiple of 8.
    u32 height;     // 0x08
    u32 cWidth;     // 0x0C chroma width/height
    // Chroma plane height: half the movie's height rounded up, then up to a multiple of 8.
    u32 cHeight;    // 0x10
    u32 current_frame;  // Index into frames. ExpandBink switches slots only if the other slot has a Y buffer.
    // The two frame slots (count used): requests from BinkGetFrameBuffersInfo, buffers from AllocateVideoFrames.
    struct {
        // ExpandBink switches if the other Y pointer is non-null. StoreVideoFrame starts at the current Y buffer.
        BinkPlane8011 y;
        BinkPlane8011 cr;  // The first cr request sets the width for both chroma planes in CalculateVideoBufferOffsets.
        BinkPlane8011 cb;  // With 0x20000 clear, Cb decoding reads from the end of Cr input and writes to cb.buffer.
        BinkPlane8011 a;  // Optional alpha plane. Bit 20 of the player flags requests it at luma size.
    } frames[2];    // 0x18
} BinkFrameBuffers8011;

#ifdef __cplusplus
struct BinkMovie;

void InitBinkMemory(void);
void FreeBinkMemory(void);
BinkMovie* OpenBinkMovie(const char* name, int loop);
void UnloadBinkMovie(BinkMovie* m);
void UpdateBinkMovie(BinkMovie* r);
void RenderBinkMovie(BinkMovie* r, f32 x, f32 y, f32 w, f32 h);
int IsBinkPlaybackFinished(BinkMovie* );
#endif

#endif
