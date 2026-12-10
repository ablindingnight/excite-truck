// Simple uncompressed TGA loading and saving (0x802B4FB0-0x802B539C). Names are guesses.
// "SimpleTGA": header checks, image load and save_simple_tga; the terrain editor reads brushes and saves
// painted maps with it. Called from: lweight, roadopac, tedash.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void* memset(void* p, int c, size_t n);
void DebugPrint(const char* fmt, ...);  // debug print
void* MemAllocType1(const char* tag, s32 size);  // MemAlloc
void MemFreeType1(void* p);                     // MemFree
s32 LoadFileFromSystem(const char* name);             // open for reading
s32 CreateFileFromName(const char* name);             // create
int FileReadExact(s32 fd, void* buf, s32 n);     // read, checked
int WriteFileData(s32 fd, const void* buf, s32 n);  // write
void FileClose(s32* fd);                     // close
}

struct TGAHeader {
    u8 idLength;      // offset 0x0
    u8 colorMapType;  // offset 0x1
    u8 imageType;     // offset 0x2
    u8 colorMap[5];   // offset 0x3
    u16 xOrigin;      // offset 0x8
    u16 yOrigin;      // offset 0xA
    u16 width;        // offset 0xC
    u16 height;       // offset 0xE
    u8 bpp;           // offset 0x10
    u8 descriptor;    // offset 0x11
};

struct SimpleTGA {
    s32 width;    // offset 0x0
    s32 height;   // offset 0x4
    u32* pixels;  // offset 0x8
};


extern "C" {

int IsTgaBppSupported(u32 bpp) {
    return bpp == 32 || bpp == 24;
}

int GetTgaSize(const char* name, s32* width, s32* height) {
    int ok = 0;
    s32 fd = LoadFileFromSystem(name);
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

int IsTgaHeaderValid(const TGAHeader* hdr, s32 count) {
    return hdr->imageType == 2 && IsTgaBppSupported(hdr->bpp) && count == hdr->width * hdr->height;
}

int LoadTgaImageData(const char* name, u32* pixels, s32 count) {
    int ok = 0;
    s32 fd = LoadFileFromSystem(name);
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

SimpleTGA* CreateSimpleTGAImage(s32 width, s32 height) {
    SimpleTGA* img = (SimpleTGA*)MemAllocType1("SimpleTGA", width * height * 4 + sizeof(SimpleTGA));
    img->width = width;
    img->height = height;
    img->pixels = (u32*)(img + 1);
    return img;
}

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

void FreeSimpleTGA(SimpleTGA* img) {
    img->pixels = 0;
    MemFreeType1(img);
}

int save_simple_tga(const char* name, const SimpleTGA* img) {
    int ok = 0;
    TGAHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.imageType = 2;
    hdr.width = img->width;
    hdr.height = img->height;
    hdr.bpp = 32;
    s32 fd = CreateFileFromName(name);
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

}  // extern "C"
