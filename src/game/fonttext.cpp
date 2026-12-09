// Bitmap font text (0x801E4A2C-0x801E4E44): string widths, line heights and aligned, formatted
// drawing, with a debug-text fallback when no font is loaded. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/fonttext.h"
#include <stdarg.h>

extern "C" {
int vsprintf(char* buf, const char* fmt, va_list args);
char* strncpy(char* dst, const char* src, size_t n);
void FreeStamp(s32 tex);
void DrawStampFrame(s32 tex, int x, int y, int glyph, u32 color);
int GetDebugTextWidth(const char* s);  // debug text width
int fn_802C501C(void);           // debug text height
void GetStampOffset(s32 tex, int* a, int* b);
int GetStampHeight(s32 tex);
void DrawCanvasText(int x, int y, const char* s, u32 color);  // debug text
}

extern const u32 gColorBlack;  // debug text shadow color
extern const u32 gColorWhite;  // debug text color

struct Font {
    ~Font(void) { FreeStamp(tex); }
    s32 tex;            // offset 0x0
    s16 glyph[256];     // offset 0x4
    s16 advance[256];   // offset 0x204
    s16 xOffset[256];   // offset 0x404
};


extern "C" {

void DeleteFont(Font* f) { delete f; }

int GetFontTextWidth(Font* f, const char* s) {
    if (f) {
        const u8* p = (const u8*)s;
        int w = 0;
        for (; *p; p++) {
            w += f->advance[*p];
        }
        return w;
    }
    return GetDebugTextWidth(s);
}

int CalculateFontStringWidth(Font* f, const char* s, int n) {
    if (f) {
        const u8* p = (const u8*)s;
        int w = 0;
        for (; *p && n > 0; n--, p++) {
            w += f->advance[*p];
        }
        return w;
    }
    return GetDebugTextWidth(s);
}

int GetFontAscentHeight(Font* f) {
    if (f) {
        int a;
        int b = 0;
        GetStampOffset(f->tex, &a, &b);
        return b;
    }
    return fn_802C501C();
}

int GetFontDescentHeight(Font* f) {
    if (f) {
        int a;
        int b = 0;
        GetStampOffset(f->tex, &a, &b);
        return GetStampHeight(f->tex) - b;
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
        for (const u8* p = (const u8*)buf; *p;) {
            int g = f->glyph[*p];
            if (g >= 0) {
                DrawStampFrame(f->tex, x + f->xOffset[*p], y, g, color);
            }
            x += f->advance[*p++];
        }
    } else {
        DrawCanvasText(x + 1, y + 1, buf, gColorBlack);
        DrawCanvasText(x, y, buf, gColorWhite);
    }
}

void FormatAndDrawText(Font* f, u32 color, u32 flags, int x, int y, const char* s, int n) {
    char buf[0x100];
    strncpy(buf, s, n);
    buf[n] = 0;
    DrawTextWithFormatting(f, color, flags, x, y, "%s", buf);
}

}  // extern "C"
