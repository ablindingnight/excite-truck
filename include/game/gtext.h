#ifndef GAME_GTEXT_H
#define GAME_GTEXT_H

struct TTHeader;
// Shared raw font record and APIs from the native gtext producer. Glyph remains private.
struct Glyph;
struct GTextFont {
    long tex;
    unsigned char height, ascent, b6;
    GTextFont* outline;
    unsigned short count;
    Glyph* glyphs;
    unsigned long unk14;
    TTHeader* texName;
};
typedef char FontSize28[sizeof(GTextFont) == 0x1C ? 1 : -1];
extern "C" {
GTextFont* gTextGetFont(const char* name);
void ReleaseGTextFont(GTextFont* font);
}
// gtext.cpp's functions, as it defines them.
#include "game/common.h"

struct GTextStyle;

typedef void (*XformFn)(f32 x, f32 y, f32* ox, f32* oy);

extern "C" {
void InitializeFontSystem(void);
void LoadEscapeSequenceData(void);
void FreeEscSequences(void);
void FreeFontTracker(void);
void SetOutlineColor(u32 mask);
void SetDefaultOutlineColor(void);
float CalculateTextWidth(GTextFont* font, const char* text, float xs);
int GetGTextFontHeight(GTextFont* font);
int GetGTextFontAscent(GTextFont* font);
void DrawColoredText(const char* text, GTextFont* font, float x, float y, unsigned long color, int align, float scale,
                     float z, float xs);
void DrawTextJustified(const char* text, GTextFont* font, u32 color, int align, f32 x, f32 y, f32 scale, f32 width,
                       f32 z, f32 xs);
void DrawWrappedText(const char* text, GTextFont* font, u32 color, int align, int ingame, f32 x, f32 y, f32 maxw,
                     f32 scale, f32 z, f32 xs);
void DrawTextWithOutlineAndAlignment(const char* text, GTextFont* font, unsigned long color, int align, float x,
                                     float y, float scale, float z);
void gTextDraw(const char* text, GTextFont* font, f32 x, f32 y);
void DrawTextScaled1(const char* text, GTextFont* font, unsigned long color, int align, float x, float y, float z);
void PrintfGText(GTextFont* font, unsigned long color, int align, float x, float y, float z, const char* fmt, ...);
void PrintFormattedText(GTextFont* font, u32 color, int align, f32 x, f32 y, f32 z, f32 scale, f32 xs, const char* fmt,
                        ...);
void PrintfGTextXform(GTextFont* font, f32 x, f32 y, f32 z, u32 color, int align, const ValMatrix* xform, f32 scale,
                      f32 xs, const char* fmt, ...);
void DrawOutlinedTextF(GTextFont* font, u32 color, int align, f32 x, f32 y, f32 z, f32 scale, f32 xs, const char* fmt,
                       ...);
GTextFont* LoadTextFont(const char* font);
void FreeTextBuffer(void);
int HasTextBuffer(void);
void SetGTextDrawing(u8 drawing);
void QueueText(const char* text, u32 color, int align, int wide, f32 x, f32 y, f32 scale);
void RenderTextWithOutline(void);
void ClearIngameText(void);
void DrawTextFormatted(GTextStyle* style, f32 x, f32 y, const char* fmt, ...);
int SwapTextDrawState(int);
void SetTextTransform(XformFn fn);
}

// A font with the look of its text: DrawTextFormatted and the profile screen draw with it. Names unproven.
struct GTextStyle {
    GTextStyle(void) {}
    GTextStyle(const char* name) {
        font = 0;
        color = -1;
        align = 9;
        scale = 1.0f;
        width_scale = 1.0f;
        font = gTextGetFont(name);
    }
    ~GTextStyle(void) {
        ReleaseGTextFont(font);
        font = 0;
    }
    f32 Width(const char* text) const { return CalculateTextWidth(font, text, width_scale) * scale; }
    void Draw(const char* text, f32 x, f32 y, f32 z) const {
        DrawColoredText(text, font, x, y, color, align, scale, z, width_scale);
    }
    GTextFont* font;  // offset 0x0
    u32 color;        // offset 0x4
    int align;        // offset 0x8
    f32 scale;        // offset 0xC
    f32 width_scale;  // offset 0x10
};

#endif
