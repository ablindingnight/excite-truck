// Helps size the rectangles around menu labels and credits by giving the letter X a width of eight pixels.
// After aligning the text, the game allows 4.5 extra pixels on its right before comparing that edge
// with the space already needed for artwork. Measuring X adds no letter to the text.
// Unused: a bitmap font would let the game measure and draw letters from a sheet of pictures.
// The game never creates that kind of font. Menu lettering uses a separate font system.
// Talks to: uistyle, widgets, gxcanvas, credits.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/fonttext.h"
#include "game/gxcanvas.h"
#include <stdarg.h>



struct Font {
    // Unused: would release the sheet of letter pictures.
    ~Font(void) { FreeStamp(tex); }
    // Unused: would hold the sheet of letter pictures.
    gxStamp* tex;       // offset 0x0
    s16 glyph[256];     // offset 0x4: stamp frame of each character (negative: not drawn)
    s16 advance[256];   // offset 0x204: x distance moved after each character
    s16 xOffset[256];   // offset 0x404: x offset at which each character's frame is drawn
};


// Unused: would discard a bitmap font and its pictures.
void DeleteFont(Font* f) { delete f; }

// Counts eight pixels per byte. Menu styles ask for the width of X.
// Unused: with a bitmap font the game would add up the letter spacings instead.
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

// Unused: would add letter spacings up to the requested byte count or the end of the text.
// Without a bitmap font it would ignore the limit and count eight pixels per byte of the entire text.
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

// Unused: would measure the height above the baseline, or return eight pixels without a font.
int GetFontAscentHeight(Font* f) {
    if (f) {
        s32 offset_x;
        s32 offset_y = 0;
        GetStampOffset(f->tex, &offset_x, &offset_y);
        return offset_y;
    }
    return GetDebugTextHeight();
}

// Unused: would measure the height below the baseline, or return zero without a font.
int GetFontDescentHeight(Font* f) {
    if (f) {
        s32 offset_x;
        s32 offset_y = 0;
        GetStampOffset(f->tex, &offset_x, &offset_y);
        return GetStampHeight(f->tex) - offset_y;
    }
    return 0;
}

// Unused: would add the heights above and below the baseline to get the line height.
int GetFontTotalHeight(Font* f) { return GetFontAscentHeight(f) + GetFontDescentHeight(f); }

// Unused: would format a line and place its letters from left to right. Right alignment would move
// the start left by the full width. Otherwise centring would move the start left by half the width.
// Top alignment would put the top of the line at the chosen height. Otherwise the game would try
// the middle, then the bottom. With none of those alignments, the baseline would stay at that height.
// A missing picture would still leave space for the letter. Without a font the game would try white
// debug text over a black copy one pixel down and right, but neither copy would show.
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

// Unused: would draw one line from the start of the text, stopping at the requested byte count or the end.
void FormatAndDrawText(Font* f, u16* pal, u32 flags, int x, int y, const char* text, int n) {
    char buf[0x100];
    strncpy(buf, text, n);
    buf[n] = 0;
    DrawTextWithFormatting(f, pal, flags, x, y, "%s", buf);
}
