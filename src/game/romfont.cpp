// ROM font text (0x802DACD4-0x802DB2A0): loads the console's ROM font and draws boot-screen
// messages with it straight onto a cleared screen. Names are guesses apart from the messages.
#include "game/common.h"
#include "game/blendpair.h"
#include <revolution/OS/OSFont.h>
#include "game/gxcanvas.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
char* strcpy(char* dst, const char* src);
void DebugPrint(const char* fmt, ...);  // debug print
void SetMemAlignment(int align);
void* MemAllocType1(const char* tag, s32 size);  // MemAlloc
void MemFreeType1(void* p);                     // MemFree
}

#include "game/unkstatics16.h"

// Unit-local (port ODR: other units define a different TexImage).
namespace {
struct TexImage {
    u32 unk0;
    void* data;  // offset 0x4
    u8 pad8[0x18];
};
}  // namespace

struct TexDesc {
    u32 format;  // offset 0x0
    u32 unk4;
    u8 pad8[0x18];
    u32 unk20;
    u32 width;   // offset 0x24
    u32 height;  // offset 0x28
    TexImage* image;  // offset 0x2C
    u8 pad30[0x4];
};

struct ScreenDesc {
    u8 format;  // offset 0x0
    u8 alpha;   // offset 0x1
    u8 pad2[2];
    u8* pixels;  // offset 0x4
    int width;   // offset 0x8
    int height;  // offset 0xC
    int stride;  // offset 0x10
    u8 pad14[0x8];
    int width2;   // offset 0x1C
    int height2;  // offset 0x20
};

extern "C" {
void* drCreateTexture(TexDesc* desc, const char* name);
void ReleaseTextureResources(void* tex);
u8* GetFramebuffer(int* width, int* height);
void UpdateFrameBuffer(void);

void gxPoint(int x, int y, u32 color);
void StartGxBlink(int x, int y, int w, int h);
}

ModuleTag lbl_8055FE68;
static const u16 lbl_8055FE70 = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055FE72 = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055FE74 = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
void* gRomFontData;  // font data
void* gRomFontSheet;  // font sheet
void* gRomFontTexture;  // font texture

static inline u8* ClearScreen(void) {
    int height;
    int width;
    width = 0;
    height = 0;
    u8* pixels = GetFramebuffer(&width, &height);
    int x;
    int y;
    u8* p;
    p = pixels;
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            p[0] = 0x10;
            p[1] = 0x80;
            p += 2;
        }
    }
    ScreenDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.format = 4;
    desc.alpha = 0x80;
    desc.pixels = pixels;
    desc.width = width;
    desc.height = height;
    desc.stride = width * 2;
    desc.width2 = width;
    desc.height2 = height;
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(&desc));
    return pixels;
}

static inline void Replace(char* s, char from, char to) {
    for (; *s; s++) {
        if (*s == from) {
            *s = to;
        }
    }
}

extern "C" {

void InitializeRomFont(void) {
    SetMemAlignment(32);
    gRomFontData = MemAllocType1("OSFontData", OSGetFontEncode() == 0 ? 0x20120 : 0x120F00);
    int ok = OSInitFont((OSFontHeader*)gRomFontData);
    if (OSGetFontEncode() == 0x120F00) {
        DebugPrint("bootscrn: using SJIS font encoding");
    }
    if (!ok) {
        DebugPrint("dr: can't init ROM font!");
        MemFreeType1(gRomFontData);
        gRomFontData = NULL;
        return;
    }
    u32 width = 0;
    gRomFontSheet = NULL;
    u32 x = 0;
    u32 y = 0;
    OSGetFontTexture("A", &gRomFontSheet, &x, &y, &width);
    TexDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.unk4 = 1;
    desc.format = 0x48;
    desc.unk20 = 1;
    desc.width = 512;
    desc.height = 512;
    TexImage image;
    memset(&image, 0, sizeof(image));
    image.unk0 = 0;
    image.data = gRomFontSheet;
    desc.image = &image;
    gRomFontTexture = drCreateTexture(&desc, "rom_tex");
}

void FreeRomFont(void) {
    if (gRomFontData) {
        ReleaseTextureResources(gRomFontTexture);
        gRomFontTexture = NULL;
        MemFreeType1(gRomFontData);
        gRomFontData = NULL;
    }
}

// Draws str with the ROM font, wrapping words past x = 570; a negative x starts at -x.
void DrawWrappedString(int x, int y, const char* str) {
    int py;
    const char* s;
    u8* image;
    int endX;
    const char* p;
    int row;
    int col;
    int cy;
    int curX;
    int sheetX = 0;
    int sheetY = 0;
    int width = 0;
    void* sheet = NULL;
    cy = y;
    if (x >= 0) {
        curX = 70;
    } else {
        int m = x >> 31;
        curX = (m ^ x) - m;
    }
    for (s = str; *s; s++) {
        if (*s == ' ') {
            endX = curX;
            p = s + 1;
            while (*p && *p != ' ') {
                u32 w = 0;
                OSGetFontWidth(p, &w);
                p++;
                endX += w;
            }
            if (endX > 570) {
                curX = 70;
                cy += 32;
                continue;
            }
        }
        OSGetFontTexture(s, &sheet, (u32*)&sheetX, (u32*)&sheetY, (u32*)&width);
        image = (u8*)sheet;
        for (row = 0; row < 24; row++) {
            py = row + cy;
            for (col = 0; col < width; col++) {
                int sy = row + sheetY;
                int sx = col + sheetX;
                int tile = sx / 8 + (sy / 8 * 512) / 8;
                int texel = sy % 8 * 8 + (sx % 8 + tile * 64);
                u8 b = image[texel / 2];
                u8 level = !(col & 1) ? ((b >> 4) & 0xF) : (b & 0xF);
                if (level) {
                    u16 c = level * 12 + 16;
                    u16 ia = (c << 8) | 0x80;
                    gxPoint(col + curX, py, (ia << 16) | ia);
                }
            }
        }
        curX += width;
    }
}

void DisplayMessageCentered(const char* msg) {
    char text[1024];
    ClearScreen();
    strcpy(text, msg);
    Replace(text, '\n', ' ');
    DrawWrappedString(320, 120, text);
    UpdateFrameBuffer();
}

// The boot screen (date/time stamp, version check and the progressive/interlaced dialog): never called in this
// build, so the compiler drops it but keeps its strings. Body reconstructed from the strings only.
static void BootScreenUnused(const char* name, int a, int b, int t[6], int dtv, int pro) {  /* Helper name unproven */
    DebugPrint("%s %d %d", name, a, b);
    DebugPrint("%d:%d:%d", t[3], t[4], t[5]);
    DebugPrint("%04d/%02d/%02d   %02d:%02d:%02d", t[0], t[1], t[2], t[3], t[4], t[5]);
    DebugPrint("Do you want to use interlaced mode?");
    DebugPrint("drDoBootScreen");
    DebugPrint("version check...");
    DebugPrint("VERSION CHECK");
    DebugPrint(pro ? "Progressive" : "Interlaced");
    DebugPrint("bootscrn: has DTV cable (old mode %s)...", dtv ? "Progressive" : "Interlaced");
    DebugPrint("dr: interlaced dialog requested!");
    DebugPrint("bootscrn: switching to progressive mode");
    DebugPrint("Screen has been set to progressive mode");
    DebugPrint("bootscrn: switching to interlaced mode");
    DebugPrint("Screen has been set to interlaced mode");
}

void RenderLoadingScreen(void) {
    ClearScreen();
    DrawWrappedString(-450, 380, "LOADING");
    UpdateFrameBuffer();
    StartGxBlink(450, 380, 120, 30);
}

}  // extern "C"

// NonMatching: a few volatile registers in the glyph address math differ, and the sinit is one
// of the epilogue-scheduled kind.
