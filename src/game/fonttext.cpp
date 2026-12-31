// Bitmap font text: string widths, line heights and aligned, formatted drawing, with a debug-text
// fallback when no font is loaded. Called by: uistyle, widgets.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/fonttext.h"
#include "game/gxcanvas.h"
#include <stdarg.h>



struct Font {
    // Unused bitmap font destructor. Would release the stamp holding its glyph images.
    ~Font(void) { FreeStamp(tex); }
    // Unused: no Font is ever made; stamp holding the glyph images, one frame each.
    gxStamp* tex;       // offset 0x0
    s16 glyph[256];     // offset 0x4: stamp frame of each character (negative: not drawn)
    s16 advance[256];   // offset 0x204: x distance moved after each character
    s16 xOffset[256];   // offset 0x404: x offset at which each character's frame is drawn
};


// Unused font deletion helper. Styles never fill the bitmap font slot and no RichCaption is created.
void DeleteFont(Font* f) { delete f; }

// The sum of the advances of the characters; the debug text width when there is no font.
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

// The same for the first n characters (the debug text width of the whole text when there is no font).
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

// The y offset of the stamp; the debug text height when there is no font.
int GetFontAscentHeight(Font* f) {
    if (f) {
        s32 offset_x;
        s32 offset_y = 0;
        GetStampOffset(f->tex, &offset_x, &offset_y);
        return offset_y;
    }
    return GetDebugTextHeight();
}

// The stamp's height minus its y offset; 0 when there is no font.
int GetFontDescentHeight(Font* f) {
    if (f) {
        s32 offset_x;
        s32 offset_y = 0;
        GetStampOffset(f->tex, &offset_x, &offset_y);
        return GetStampHeight(f->tex) - offset_y;
    }
    return 0;
}

// Unused bitmap text metric. Would return the stamp height for a font or the debug text height for null.
int GetFontTotalHeight(Font* f) { return GetFontAscentHeight(f) + GetFontDescentHeight(f); }

// Formats the text and draws it a character at a time from (x, y). Horizontally flag 2 subtracts the text width from
// x, else flag 4 subtracts half of it; vertically flag 8 adds the ascent to y, else flag 0x10 adds (ascent - descent)
// / 2, else flag 0x40 subtracts the descent. Without a font it draws debug text in white over a black copy 1 pixel to
// the right and below.
void DrawTextWithFormatting(Font* f, u16* pal, u32 flags, int x, int y, const char* fmt, ...) {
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
                DrawStampFrame(f->tex, x + f->xOffset[*character], y, glyph_index, pal);
            }
            x += f->advance[*character++];
        }
    } else {
        DrawDebugText(x + 1, y + 1, buf, gColorBlack);
        DrawDebugText(x, y, buf, gColorWhite);
    }
}

// Draws only the first n characters of text.
void FormatAndDrawText(Font* f, u16* pal, u32 flags, int x, int y, const char* text, int n) {
    char buf[0x100];
    strncpy(buf, text, n);
    buf[n] = 0;
    DrawTextWithFormatting(f, pal, flags, x, y, "%s", buf);
}
