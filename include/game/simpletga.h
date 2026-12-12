#ifndef GAME_SIMPLETGA_H
#define GAME_SIMPLETGA_H
// The existing simpletga.cpp image record and API, shared by terrain-map clients.
#include "types.h"

struct SimpleTGA {
    s32 width;    // offset 0x0
    s32 height;   // offset 0x4
    u32* pixels;  // offset 0x8
};

extern "C" {
SimpleTGA* CreateSimpleTGAImage(s32 width, s32 height);
SimpleTGA* LoadTextureImage(const char* name);
void FreeSimpleTGA(SimpleTGA* img);
int save_simple_tga(const char* name, const SimpleTGA* img);
}

#endif
