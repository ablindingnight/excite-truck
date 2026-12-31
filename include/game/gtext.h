#ifndef GAME_GTEXT_H
#define GAME_GTEXT_H
// Bitmap font records and inline style helpers.
// gtext.cpp loads fonts, measures and wraps text, and queues it for drawing.

struct TTHeader;
// The font record as stored in a .gtx resource ('GTEX', version 8); Glyph is defined in gtext.cpp.
struct Glyph;
// Font tracked by name and reference count in the text renderer. Holds glyphs,
// vertical metrics, a texture and an outline font pointer.
struct GTextFont {
    // Texture loaded with the font (gTextGetFont); every text draw binds it, and the release paths forget it.
    long tex;
    // From the .gtx file, in font pixels: height spaces lines, aligns tops; descent sets baselines; ascent never used.
    unsigned char height, ascent, descent;
    // When present, DrawColoredText draws this font before the fill pass.
    GTextFont* outline;
    // Glyphs in the font (swapped on load); gTextGetFont swaps that many glyph records.
    unsigned short count;
    // Glyph metrics and UV table. On first load with swapped set, gTextGetFont byte-swaps the offset and adds the font
    // base.
    Glyph* glyphs;
    // Font loading swaps this word but only rebases the neighboring glyph and texture offsets. No later use was found.
    unsigned long unk14;
    // The .gtx's texture header (swapped and rebased by gTextGetFont), from which the font's texture loads.
    TTHeader* texHeader;
};
typedef char FontSize28[sizeof(GTextFont) == 0x1C ? 1 : -1];
GTextFont* gTextGetFont(const char* name);
void ReleaseGTextFont(GTextFont* font);
// gtext.cpp's functions, as it defines them.
#include "game/common.h"

struct GTextStyle;

typedef void (*XformFn)(f32 x, f32 y, f32* ox, f32* oy);

void gTextBegin(void);
void LoadEscapeSequenceData(void);
void FreeEscSequences(void);
void FreeFontTracker(void);
void SetOutlineColor(u32 color);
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
void DrawVerticalText(const char* text, GTextFont* font, unsigned long color, int align, float x, float y, float scale,
                      float z);
void gTextDraw(const char* text, GTextFont* font, f32 x, f32 y);
void DrawTextScaled1(const char* text, GTextFont* font, unsigned long color, int align, float x, float y, float z);
void PrintfGText(GTextFont* font, unsigned long color, int align, float x, float y, float z, const char* fmt, ...);
void PrintFormattedText(GTextFont* font, u32 color, int align, f32 x, f32 y, f32 z, f32 scale, f32 xs, const char* fmt,
                        ...);
void PrintfGTextXform(GTextFont* font, f32 x, f32 y, f32 z, u32 color, int align, const ValMatrix* xform, f32 scale,
                      f32 xs, const char* fmt, ...);
void PrintfGText2D(GTextFont* font, u32 color, int align, f32 x, f32 y, f32 z, f32 scale, f32 xs, const char* fmt, ...);
GTextFont* InitIngameText(const char* font);
void FreeIngameText(void);
int HasTextBuffer(void);
void SetGTextDrawing(u8 drawing);
void QueueText(const char* text, u32 color, int align, int wide, f32 x, f32 y, f32 scale);
void FlushIngameText(void);
void ClearIngameText(void);
void DrawTextFormatted(GTextStyle* style, f32 x, f32 y, const char* fmt, ...);
int SwapTextDrawState(int);
void SetTextTransform(XformFn fn);

// A font with its colour, alignment, scale and gap scale; the uiobjs styles, the profile screen and the E3 track picker
// draw with it.
struct GTextStyle {
    // Leaves the font and style fields unset in the unused profile name controls.
    GTextStyle(void) {}
    // Looks up the named font and starts with color -1, alignment 9 and both scales at 1.
    GTextStyle(const char* name) {
        font = 0;
        color = -1;
        align = 9;
        scale = 1.0f;
        gap_scale = 1.0f;
        font = gTextGetFont(name);
    }
    // Releases the font and clears the style's font pointer.
    ~GTextStyle(void) {
        ReleaseGTextFont(font);
        font = 0;
    }
    // Measures text with the style's gap scale, then multiplies by the style scale. Only unused name controls call it.
    f32 Width(const char* text) const { return CalculateTextWidth(font, text, gap_scale) * scale; }
    // Passes the text and position to DrawColoredText with the style's font, color, alignment, scale and gap scale.
    void Draw(const char* text, f32 x, f32 y, f32 z) const {
        DrawColoredText(text, font, x, y, color, align, scale, z, gap_scale);
    }
    // The named constructor acquires the font for measuring and drawing text. The default constructor leaves it unset.
    GTextFont* font;  // offset 0x0
    // Packed text color. The named-font constructor starts at opaque white. The empty constructor leaves it unset.
    u32 color;        // offset 0x4
    // Draw passes these alignment bits to DrawColoredText. The named-font constructor starts at 9.
    int align;        // offset 0x8
    // Multiplies the measured text width as well as scaling the draw. Profile text uses the smaller fit factor.
    f32 scale;        // offset 0xC
    // Scale of the glyphs' pre + post gaps in Width and Draw: 1 from the named constructor, never changed.
    f32 gap_scale;    // offset 0x10
};

// The text renderer steps over one, two or three bytes according to the lead byte.
static inline const char* NextTextGlyph(const char* text) {
    const unsigned char* bytes = (const unsigned char*)text;
    if ((*bytes & 0xF0) == 0xE0) return text + 3;
    if ((*bytes & 0xE0) == 0xC0) return text + 2;
    return text + 1;
}

#endif
