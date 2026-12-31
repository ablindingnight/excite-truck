#ifndef GAME_SIMPLETGA_H
#define GAME_SIMPLETGA_H
// Uncompressed TGA image record, header, and load/save API (simpletga.cpp; TGAHeader also used by gx.cpp).
#include "types.h"

// Image size and pixel pointer. CreateSimpleTGAImage puts the pixels after this header.
struct SimpleTGA {
    // Unused: only the terrain editor (mode 21, never reached) makes these images. Width: pixels in each row.
    s32 width;    // offset 0x0
    // Unused: only the terrain editor (mode 21) makes these images. Height in pixels; rows are stored bottom first.
    s32 height;   // offset 0x4
    // 32-bit pixels stored directly after the image header and freed with it.
    u32* pixels;  // offset 0x8
};

// The 18 bytes before the pixels of a TGA file.
struct TGAHeader {
    // The screenshot header would have no image ID bytes. File creation fails before the header can be written.
    u8 idLength;      // offset 0x0
    // The 24-bit screenshot would use direct color without a palette. File creation fails before this runs.
    u8 colorMapType;  // offset 0x1
    // Both writers use type 2. The simple reader requires that type and a 24-bit or 32-bit pixel depth.
    u8 imageType;     // offset 0x2
    u8 colorMap[5];   // offset 0x3: unused
    // Unused horizontal origin. The screenshot writer would swap a zero halfword, but file creation fails first.
    u16 xOrigin;      // offset 0x8
    // Unused vertical origin fixed at zero alongside descriptor zero. No US screenshot reaches the TGA header write.
    u16 yOrigin;      // offset 0xA
    // Unused: no TGA is read or written (tedash never runs; screenshots open no file). Image width in pixels.
    u16 width;        // offset 0xC
    // Unused for the same reason. Image height in pixels; the reader checks width x height against the pixel count.
    u16 height;       // offset 0xE
    // Bits per pixel. Type 2 accepts 24 or 32, but the loader cannot open input here. The writable file system is null.
    u8 bpp;           // offset 0x10
    // Zero would mark a lower left origin and no attribute bits. The screenshot cannot open its output file.
    u8 descriptor;    // offset 0x11
};

SimpleTGA* CreateSimpleTGAImage(s32 width, s32 height);
SimpleTGA* LoadTextureImage(const char* name);
void FreeSimpleTGA(SimpleTGA* img);
int save_simple_tga(const char* name, const SimpleTGA* img);

#endif
