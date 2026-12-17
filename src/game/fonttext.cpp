// Bitmap font text (0x801E4A2C-0x801E4E44): string widths, line heights and aligned, formatted
// drawing, with a debug-text fallback when no font is loaded. Names are guesses.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/fonttext.h"
#include <stdarg.h>

extern "C" {
extern const u32 gColorBlack;  // debug text shadow color
extern const u32 gColorWhite;  // debug text color
void FreeStamp(s32 tex);
void DrawStampFrame(s32 tex, int x, int y, int glyph, u32 color);
int GetDebugTextWidth(const char* str);  // debug text width
int GetDebugTextHeight(void);           // debug text height
void GetStampOffset(s32 tex, int* a, int* b);
int GetStampHeight(s32 tex);
extern "C" void DrawCanvasText(int x, int y, const char* str, u32 color);  // debug text
}


struct Font {
    ~Font(void) { FreeStamp(tex); }
    s32 tex;            // offset 0x0
    s16 glyph[256];     // offset 0x4
    s16 advance[256];   // offset 0x204
    s16 xOffset[256];   // offset 0x404
};


extern "C" {

void DeleteFont(Font* f) { delete f; }

int GetFontTextWidth(Font* f, const char* text) {
    if (f) {
        const u8* character = (const u8*)text;
        int w = 0;
        for (; *character; character++) {
            w += f->advance[*character];
        }
        return w;
    }
    return GetDebugTextWidth(text);
}

int CalculateFontStringWidth(Font* f, const char* text, int n) {
    if (f) {
        const u8* character = (const u8*)text;
        int w = 0;
        for (; *character && n > 0; n--, character++) {
            w += f->advance[*character];
        }
        return w;
    }
    return GetDebugTextWidth(text);
}

int GetFontAscentHeight(Font* f) {
    if (f) {
        int offset_x;
        int offset_y = 0;
        GetStampOffset(f->tex, &offset_x, &offset_y);
        return offset_y;
    }
    return GetDebugTextHeight();
}

int GetFontDescentHeight(Font* f) {
    if (f) {
        int offset_x;
        int offset_y = 0;
        GetStampOffset(f->tex, &offset_x, &offset_y);
        return GetStampHeight(f->tex) - offset_y;
    }
    return 0;
}

int GetFontTotalHeight(Font* f) { return GetFontAscentHeight(f) + GetFontDescentHeight(f); }

void DrawTextWithFormatting(Font* f, u32 color, u32 flags, int x, int y, const char* fmt, ...) {
    char buf[0x1000];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    int w = GetFontTextWidth(f, buf);
    if (flags & 2) {
        x -= w;
    } else if (flags & 4) {
        x -= w / 2;
    }
    if (flags & 8) {
        y += GetFontAscentHeight(f);
    } else if (flags & 0x10) {
        y += (GetFontAscentHeight(f) - GetFontDescentHeight(f)) / 2;
    } else if (flags & 0x40) {
        y -= GetFontDescentHeight(f);
    }
    if (f) {
        for (const u8* character = (const u8*)buf; *character;) {
            int glyph_index = f->glyph[*character];
            if (glyph_index >= 0) {
                DrawStampFrame(f->tex, x + f->xOffset[*character], y, glyph_index, color);
            }
            x += f->advance[*character++];
        }
    } else {
        DrawCanvasText(x + 1, y + 1, buf, gColorBlack);
        DrawCanvasText(x, y, buf, gColorWhite);
    }
}

void FormatAndDrawText(Font* f, u32 color, u32 flags, int x, int y, const char* text, int n) {
    char buf[0x100];
    strncpy(buf, text, n);
    buf[n] = 0;
    DrawTextWithFormatting(f, color, flags, x, y, "%s", buf);
}

}  // extern "C"
