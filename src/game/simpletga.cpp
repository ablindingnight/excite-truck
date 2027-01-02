// Unused: the terrain editor would use TGA pictures as brushes and save painted maps as TGA files.
// The game never opens that editor. The game cannot list brush files on the disc or open the editor's
// files for reading or writing at the locations the editor uses.
// The reader would first check for an uncompressed true-color image with 24 or 32 bits per pixel
// and read the width and height in the console's byte order, high byte first.
// It would then reopen the file and read pixels immediately after the header. Each pixel would take
// four bytes in memory. Reading a 24-bit pixel would leave the fourth byte unspecified.
// Once the first header passed, the reader would return an image even if the second open or read failed,
// so some or all of the pixels could be missing.
// The writer would save 32-bit pixels and report success if it created the file,
// even if the header or pixels were only partly written.
// Talks to: tedash, lweight, roadopac, file.
#include <string.h>
#include "game/common.h"
#include "game/file.h"
#include "game/simpletga.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"

// Unused: would accept 24 or 32 bits per pixel when reading a TGA brush. The game never opens the terrain
// editor, and the disc file system cannot list the brushes.
int IsTgaBppSupported(u32 bpp) {
    return bpp == 32 || bpp == 24;
}

// Reads the header of a TGA file; true (with its width and height) only for an uncompressed truecolor image (type 2)
// of a supported depth.
int GetTgaSize(const char* name, s32* width, s32* height) {
    int ok = 0;
    int fd = LoadFileFromSystem(name);
    if (fd != -1) {
        TGAHeader hdr;
        if (FileReadExact(fd, &hdr, sizeof(hdr)) && hdr.imageType == 2 && IsTgaBppSupported(hdr.bpp)) {
            ok = 1;
            *width = hdr.width;
            *height = hdr.height;
        }
        FileClose(&fd);
    }
    return ok;
}

// True for a type 2 header of a supported depth whose width times height equals count.
int IsTgaHeaderValid(const TGAHeader* hdr, s32 count) {
    return hdr->imageType == 2 && IsTgaBppSupported(hdr->bpp) && count == hdr->width * hdr->height;
}

// Reads count pixels from the file after its header: 32 bit files in one read, 24 bit files 3 bytes a pixel. Returns
// 1 on success.
int LoadTgaImageData(const char* name, u32* pixels, s32 count) {
    int ok = 0;
    int fd = LoadFileFromSystem(name);
    if (fd != -1) {
        TGAHeader hdr;
        if (FileReadExact(fd, &hdr, sizeof(hdr)) && IsTgaHeaderValid(&hdr, count)) {
            if (hdr.bpp == 32) {
                ok = FileReadExact(fd, pixels, count * 4);
            } else {
                ok = 1;
                for (int i = 0; ok && i < count; pixels++, i++) {
                    u32 px;
                    if (FileReadExact(fd, &px, 3)) {
                        *pixels = px;
                    } else {
                        ok = 0;
                    }
                }
            }
        }
        FileClose(&fd);
    }
    return ok;
}

// Allocates an image with its width * height 32 bit pixels in the same block, right after the SimpleTGA record.
SimpleTGA* CreateSimpleTGAImage(s32 width, s32 height) {
    SimpleTGA* img = (SimpleTGA*)MemAlloc("SimpleTGA", width * height * 4 + sizeof(SimpleTGA));
    img->width = width;
    img->height = height;
    img->pixels = (u32*)(img + 1);
    return img;
}

// Loads a TGA file as a new image; 0 when GetTgaSize rejects the file (also a wrong type or depth). A failed pixel
// read is not reported.
SimpleTGA* LoadTextureImage(const char* name) {
    SimpleTGA* img = 0;
    s32 width;
    s32 height;
    if (GetTgaSize(name, &width, &height)) {
        img = CreateSimpleTGAImage(width, height);
        LoadTgaImageData(name, img->pixels, img->width * img->height);
    }
    return img;
}

// Clears the pixel pointer and frees the single allocation containing the image header and pixels.
void FreeSimpleTGA(SimpleTGA* img) {
    img->pixels = 0;
    MemFreeType1(img);
}

// Writes the image as a 32 bit type 2 TGA file; returns 0 (after a debug message) when the file cannot be created.
int save_simple_tga(const char* name, const SimpleTGA* img) {
    int ok = 0;
    TGAHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.imageType = 2;
    hdr.width = img->width;
    hdr.height = img->height;
    hdr.bpp = 32;
    int fd = CreateFileFromName(name);
    if (fd != -1) {
        WriteFileData(fd, &hdr, sizeof(hdr));
        WriteFileData(fd, img->pixels, img->width * 4 * img->height);
        FileClose(&fd);
        ok = 1;
    } else {
        DebugPrint("save_simple_tga: Can't create \"%s\"", name);
    }
    return ok;
}
