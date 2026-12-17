// Bink movie playback and audio memory.
#ifndef GAME_BINK_H
#define GAME_BINK_H

#include <types.h>

// One video plane buffer request.
typedef struct BinkPlane8011 {
    s32 wanted;
    void *buffer;
    u32 pitch;
} BinkPlane8011;

// Frame buffer layout filled in by BinkGetFrameBuffersInfo.
typedef struct BinkFrameBuffers8011 {
    s32 count;      // frames (1 or 2)
    u32 width;      // 0x04 luma width/height
    u32 height;     // 0x08
    u32 cWidth;     // 0x0C chroma width/height
    u32 cHeight;    // 0x10
    u32 current_frame;
    struct {
        BinkPlane8011 y;
        BinkPlane8011 cr;
        BinkPlane8011 cb;
        BinkPlane8011 a;
    } frames[2];    // 0x18
} BinkFrameBuffers8011;

#ifdef __cplusplus
struct BinkMovie;

extern "C" {
void InitializeBinkAudioMemory(void);
void FreeBinkMemory(void);
BinkMovie* OpenBinkMovie(const char* name, int loop);
void UnloadBinkMovie(BinkMovie* m);
void UpdateBinkMovie(BinkMovie* r);
void RenderBinkMovie(BinkMovie* r, f32 x, f32 y, f32 w, f32 h);
int IsBinkPlaybackFinished(BinkMovie* );
}
#endif

#endif
