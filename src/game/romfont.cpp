// The Wii ROM font supplies LOADING at graphics startup and the disc error screens in any mode (Excite Race,
// Challenge, Versus and Tutorial). Both paths clear the frame buffer, plot glyph pixels from the font sheet
// with gxPoint and show the buffer. The rom_tex texture made at startup is released at shutdown but neither
// draw uses it.
// LOADING starts at (450, 380) with a 120 by 30 pixel blink area. For a disc error, drIdle passes the message
// to DisplayMessageCentered. It replaces line breaks with spaces and starts at (70, 120), despite the name.
// Unused: the reconstructed boot dialog (stripped) and the SJIS log branch (a 16-bit result cannot equal
// 0x120F00). The font failure message goes to silent DebugPrint.
// Talks to: gx, gxcanvas, drtex, discerr, OSFont.
#include <string.h>
#include "game/common.h"
#include "game/romfont.h"
#include "game/drtex.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include <revolution/OS/OSFont.h>
#include "game/gxcanvas.h"

#include "game/unkstatics16.h"
#include "game/gx.h"

OSFontHeader* gRomFontData;  // font data
void* gRomFontSheet;  // font sheet
GXTex* gRomFontTexture;  // font texture

// Fills every 2-byte pixel of the frame buffer with 0x10, 0x80 and makes the frame buffer the current canvas (format
// 4, flags 0x80); returns its pixels.
static inline u8* ClearScreen(void) {
    s32 height;
    s32 width;
    width = 0;
    height = 0;
    u8* pixels = (u8*)GetFramebuffer(&width, &height);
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
    gxCanvas desc;
    memset(&desc, 0, sizeof(desc));
    desc.fmt = 4;
    desc.flags = 0x80;
    desc.data = pixels;
    desc.w = width;
    desc.h = height;
    desc.stride = width * 2;
    desc.bounds.right = width;
    desc.bounds.bottom = height;
    SetCurrentCanvas(&desc);
    return pixels;
}

// Replaces every matching character in place up to the terminator. DisplayMessageCentered changes newlines to spaces.
static inline void Replace(char* text, char from, char to) {
    for (; *text; text++) {
        if (*text == from) {
            *text = to;
        }
    }
}

// Allocates 0x20120 bytes for encoding 0 or 0x120F00 otherwise. If OSInitFont fails, calls silent DebugPrint,
// frees the data and clears the pointer. On success builds the 512x512 rom_tex texture from the sheet for "A".
void InitializeRomFont(void) {
    SetMemAlignment(32);
    gRomFontData = (OSFontHeader*)MemAlloc("OSFontData", OSGetFontEncode() == 0 ? 0x20120 : 0x120F00);
    int ok = OSInitFont(gRomFontData);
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
    GXTexDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.mode = 1;
    desc.format = 0x48;
    desc.lods = 1;
    desc.w = 512;
    desc.h = 512;
    TexImage image;
    memset(&image, 0, sizeof(image));
    image.pal = NULL;
    image.tex = (u8*)gRomFontSheet;
    desc.data = &image;
    gRomFontTexture = drCreateTexture(&desc, "rom_tex");
}

// CleanupGraphicsAndDisplay releases the ROM font texture and data here.
void FreeRomFont(void) {
    if (gRomFontData) {
        ReleaseTextureResources(gRomFontTexture);
        gRomFontTexture = NULL;
        MemFreeType1(gRomFontData);
        gRomFontData = NULL;
    }
}

// Start at -x for a negative x, otherwise 70. At a space, if the next word alone would pass 570 from the
// current pen position, skip the space and move to x = 70, 32 pixels down. The test omits the space's width.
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
    u32 sheetX = 0;
    u32 sheetY = 0;
    int width = 0;
    void* sheet = NULL;
    cy = y;
    if (x >= 0) {
        curX = 70;
    } else {
        curX = x < 0 ? -x : x;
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
        OSGetFontTexture(s, &sheet, &sheetX, &sheetY, (u32*)&width);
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

// drIdle flattens line breaks in a copy of the disc message before wrapping it.
void DisplayMessageCentered(const char* msg) {
    char text[1024];
    ClearScreen();
    strcpy(text, msg);
    Replace(text, '\n', ' ');
    DrawWrappedString(320, 120, text);
    UpdateFrameBuffer();
}

// Unused: boot date, version and progressive/interlaced dialog. No caller or linked body. Reconstructed
// from the surviving strings alone.
static void BootScreenUnused(const char* name, int a, int b, int t[6], int dtv, int pro) {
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

// Clears the frame buffer, starts LOADING at (450, 380), updates the buffer and starts a 120 by 30 blink there.
void RenderLoadingScreen(void) {
    ClearScreen();
    DrawWrappedString(-450, 380, "LOADING");
    UpdateFrameBuffer();
    StartGxBlink(450, 380, 120, 30);
}
