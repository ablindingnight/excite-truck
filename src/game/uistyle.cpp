// Set fonts, colors, alignment and background art for menu labels and controls.
// 1. Menus can hold 256 styles. In styles.val use the style number if given, otherwise
//    look up the name. Skip definitions with neither, or with a number outside 0 to 255.
//    Unknown names all select style 26. The last definition for each number wins.
// 2. A control can claim the first unused style number for a temporary style. If none
//    is free, the game stops. Removing the control frees its style. Closing the menu
//    system frees all remaining styles.
// 3. Size a label using the widest line and the sum of the line heights at the requested
//    font size. Draw the letters at that size but space lines at the font's original height.
// 4. Draw the picture before the text. With neither an image nor an art set, draw a
//    colored background only for odd state numbers. Even numbers use the control's
//    "off" position and effects, odd numbers its "on" settings. The state also selects
//    the text color. Styles can add shadows, glowing buttons or cycling highlight colors.
// Unused: the older method of drawing menu labels would leave out the letters even
// when the label has a textured font.
// Talks to: uiapi, widgets, credits, gtext, gart, image, gxcanvas and uidraw.
#include "game/argb.h"
#include "game/locale.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/image.h"
#include "game/gxcanvas.h"
#include "game/gtime.h"
#include "game/uidraw.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/uistyle.h"
#include "game/gtext.h"
#include "game/fonttext.h"
#include "game/mathutil.h"
#include <math.h>
struct UIStyleRecordFields {
    // The style's .gtx font, or 0 without one; the style width, height, cursor and draw code use it.
    GTextFont* TextFont(void) const { return text_font; }
    u8 active; // 1 while the slot is in use.
    // Unused: only ever null (InitUIStyle and the zeroed default), so every bitmap_font branch is dead.
    BitmapFont* bitmap_font;
    // "font_name" if a .gtx (uifnt_o.gtx or uifnt.gtx shipped); a .fnt name would get uifnt.gtx.
    GTextFont* text_font;
    // Text colors: off, on, off highlighted, on highlighted, then the off text_effect word.
    u32 foreground_colors[5];
    // Box colors behind the label: off, on, off highlighted, on highlighted, then off again.
    u32 background_colors[5];
    // "font_size" in pixels (1 to 50 shipped); under 1 draws at the font's own size.
    f32 height;      // +0x34
    // Horizontal 1 left, 2 right, 4 center plus vertical 8 top, 16 middle, 32 baseline, 64 bottom; 9 by default.
    int alignment_flags;
    // Off/on text_effect (0 to 6, or a color word) and "offset" x, y; "ext_art" picture; button_picture, always -1.
    int off_text_effect, on_text_effect, off_offset_x, off_offset_y, on_offset_x, on_offset_y, ext_art, button_picture;
    // Unused: "button_x" and "button_y", the button picture's offset; it draws only with button_art, always null.
    f32 button_x, button_y;
    // Unused: a "stamp" that is not .img or .art; all 15 in styles.val are .art, so it stays null.
    gxStamp* stamp;
    // Unused: a .img "stamp"; all 15 in styles.val are .art, so it stays null.
    gArtSet* image;
    gArtSet* art;  // art sets (gArt)
    // Unused: only ever null (InitUIStyle), so the button picture never draws.
    gArtSet* button_art;
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char CheckUIStyleRecord[sizeof(UIStyleRecordFields) == 0x74 ? 1 : -1];

typedef char CheckUIStyleInput[sizeof(UIStyleInputFields) == 0x58 ? 1 : -1];
typedef char CheckStylePointerWidth[(sizeof(void*) == 4 && sizeof(u32) == 4) ? 1 : -1];
#endif
struct UIStyleNameFields {
    // The style slot (UIStyleId) for the name; LookupStyleValue returns it.
    int value;
    // The STYLE_ name a styles.val node gives in "style_name".
    const char* name;
};
extern UIStyleRecordFields gUIStyles[256];


void FreeUIStyles(void);
void InitUIStyle(UIStyleRecordFields* style, const UIStyleInputFields* input);
UIStyleRecordFields* GetUIStyle(int i);
f32 GetStyleTextScale(UIStyleRecordFields* style);


extern UIStyleRecordFields gDefaultUIStyle;
void LoadUIStyleTable(void);

















































// Takes the smaller coordinate for the left or top text bound, returning the second value on a tie.
template <class T> static inline T StyleMinimum(const T& a, const T& b) {
    return a < b ? a : b;
}

int IsImgFileName(const char* name);
int IsArtFileName(const char* name);
u32 FixLowColorAlpha(u32 color);
void SetUIStyle(int i, const UIStyleInputFields* input);
int CountCharacterOccurrences(const signed char* text, signed char value);
f32 CalculatePrefixTextWidth(GTextFont* font, const char* text, int n);
void FreeUIStyles(void);
UIStyleRecordFields* GetUIStyle(int i);
f32 GetStyleTextScale(UIStyleRecordFields* style);
int LookupStyleValue(const char* name);
void InitUIStyle(UIStyleRecordFields* style, const UIStyleInputFields* input);
u32 ParseUIStyleColor(const char* text);
void CalculateScreenPositionF(f32* px, f32* py, f32 x, f32 y);
u32 BlendStyleARGB(u32 a, u32 b, f32 t);
void ParseUIStyleColors(UIStyleBlock* out, ValueNode* node);
void LoadUIStyleTable(void);

// Fill all 256 style slots with the default (alignment 9 = left + top), then load styles.val over them.
void InitUIStyles(void) {
    memset(&gDefaultUIStyle, 0, sizeof(gDefaultUIStyle));
    gDefaultUIStyle.alignment_flags = 9;
    for (int i = 0; i < 256; i++)
        gUIStyles[i] = gDefaultUIStyle;
    LoadUIStyleTable();
}

// Frees the UI styles (FreeUIStyles); UIEndMode calls it.
void UIStyleEnd(void) {FreeUIStyles();}

// Checks for .img anywhere in the name, case sensitively. No shipped UI style takes the image branch.
int IsImgFileName(const char* name) {
    return strstr(name, ".img") != 0;
}

// Checks for .art anywhere in the name after the image test. All shipped style resources match.
int IsArtFileName(const char* name) {
    return strstr(name, ".art") != 0;
}

// An alpha of 1 to 31 is raised to 255 (opaque); 0 stays fully transparent.
u32 FixLowColorAlpha(u32 color) {
    u8 alpha = color >> 24;
    if (alpha < 32 && alpha != 0) alpha = 255;
    return (alpha<<24)|(color&0xFFFFFF);
}

// Initializes the global style slot already chosen by the table loader or free-slot search.
void SetUIStyle(int i, const UIStyleInputFields* input) {
    InitUIStyle(&gUIStyles[i], input);
}

// Build a style in the first unused slot and return its index; panics when all 256 are in use.
int AllocUIStyle(const UIStyleInputFields* input) {
    UIStyleRecordFields* p = gUIStyles;
    for(int i=0;i<256;p++,i++) {
        if (!p->active) {
            SetUIStyle(i, input);
            return i;
        }
    }
    GamePanic("UIStyle: too many styles");
    return -1;
}

// Release the slot's fonts, stamp, image and art sets, then reset it to the default style.
void ReleaseUIStyleRecord(int i) {
    UIStyleRecordFields* s = &gUIStyles[i];
    if (s->bitmap_font) DeleteFont(s->bitmap_font);
    if (s->text_font) ReleaseGTextFont(s->text_font);
    if (s->stamp) FreeStamp(s->stamp);
    if (s->image) ReleaseImage(s->image);
    if (s->art) gArtForget(s->art);
    if (s->button_art) gArtForget(s->button_art);
    gUIStyles[i] = gDefaultUIStyle;
    s->active = 0;
}

// The style's alignment flags; MutableMulti::Draw and CreditsFireText::Draw read them.
int GetUIStyleFlags(int i) {return GetUIStyle(i)->alignment_flags;}

// Width of one line of text in the style's font at the style's scale; 0 without a text font.
f32 GetStyledTextWidth(int i, const char* text) {
    UIStyleRecordFields* s = GetUIStyle(i);
    if (s->TextFont()) {
        f32 scale = GetStyleTextScale(s);
        f32 width = CalculateTextWidth(s->TextFont(), text, 1.0f);
        width *= scale;
        return width;
    }
    return 0.0f;
}

// The style's text offset on axis 0 (x) or 1 (y): the "off" offset only when frame is exactly 2, else the "on"
// offset. (DrawStyledLabel picks by frame & 1 instead.)
int GetStyleTextOffset(int i, int axis, int frame) {
    UIStyleRecordFields* s = GetUIStyle(i);
    if (axis == 0) {
        if (frame == 2) return s->off_offset_x;
        return s->on_offset_x;
    }
    if (axis == 1) {
        if (frame == 2) return s->off_offset_y;
        return s->on_offset_y;
    }
    return 0;
}

// How many times the character value appears in the text.
int CountCharacterOccurrences(const signed char* text, signed char value) {
    int n = 0;
    while (*text) {
        if (*text == value) n++;
        text++;
    }
    return n;
}

// Width of the first n bytes of text at scale 1 (one line of a multi-line string).
// The n bytes and their terminator must fit in 2048 bytes.
f32 CalculatePrefixTextWidth(GTextFont* font, const char* text, int n) {
    char buffer[2048];
    strncpy(buffer, text, n);
    buffer[n] = 0;
    return CalculateTextWidth(font, buffer, 1.0f);
}

// Integer version of CalculateTextBounds: outputs are left, top, right, bottom truncated.
void ConvertTextRect(int style, const char* text, int x, int y, int* a, int* b, int* c, int* d) {
    f32 fa, fb, fc, fd;
    CalculateTextBounds(style, text, x, y, &fa, &fb, &fc, &fd);
    *a = (int)fa;
    *b = (int)fb;
    *c = (int)fc;
    *d = (int)fd;
}

// Bounding box of what the style draws at (x, y): its stamp or image plus the text, shifted by the alignment flags
// (2 = right, 4 = centre; 64 = bottom, 16 = middle, 32 = baseline) and widened by the on/off offsets.
void CalculateTextBounds(int style, const char* text, f32 x, f32 y, f32* outLeft, f32* outTop, f32* outRight,
                         f32* outBottom) {
    f32 width;
    UIStyleRecordFields* s = GetUIStyle(style);
    f32 left = x, top = y, right = x, bottom = y;
    f32 height, dx, dy;
    if (s->stamp) {
        s32 ox, oy;
        GetStampOffset(s->stamp, &ox, &oy);
        int width = GetStampWidth(s->stamp);
        int height = GetStampHeight(s->stamp);
        left = StyleMinimum(x, x - ox);
        right = StyleMaximum(right, width + (x - ox));
        top = StyleMinimum(top, y - oy);
        bottom = StyleMaximum(bottom, height + (y - oy));
    } else if (s->image) {
        right = StyleMaximum(x, x + GetImageWidth(s->image));
        bottom = StyleMaximum(bottom, y + GetImageHeight(s->image));
    }
    if (text) {
        height = 0.0f;
        int lines = CountCharacterOccurrences((const signed char*)text, 10) + 1;
        if (s->bitmap_font) height = (f32)lines * (f32)GetFontTotalHeight(s->bitmap_font);
        GTextFont* font = s->TextFont();
        if (font) {
            if (s->height < 1.0f)
                height = (f32)lines * (f32)GetGTextFontHeight(font);
            else
                height = (s->height * (lines * GetGTextFontHeight(font))) / GetGTextFontHeight(font);
        }
        width = 0.0f;
        for(int i=0;i<lines;i++) {
            const char* end = strchr(text, 10);
            int n;
            if (end)
                n = end - text;
            else
                n = (int)strlen(text);
            if (s->bitmap_font) width = StyleMaximum(width, (f32)CalculateFontStringWidth(s->bitmap_font, text, n));
            if (s->TextFont()) {
                if (s->height < 1.0f)
                    width = StyleMaximum(width, CalculatePrefixTextWidth(s->TextFont(), text, n));
                else {
                    width = StyleMaximum(width, (s->height * CalculatePrefixTextWidth(s->text_font, text, n)) /
                                                    GetGTextFontHeight(s->text_font));
                }
            }
            end = strchr(text, 10);
            text = end;
            if (text) text++;
        }
        dx = 0.0f;
        dy = 0.0f;
        if (s->alignment_flags & 2)
            dx = -width;
        else if (s->alignment_flags & 4)  // center horizontally
            dx = (-width) / 2.0f;
        if (s->alignment_flags & 64)
            dy = -height;
        else if (s->alignment_flags & 16)  // center vertically
            dy = (-height) / 2.0f;
        else if (s->alignment_flags & 32) {
            dy = 0.0f;
            if (s->bitmap_font) dy = -(f32)GetFontAscentHeight(s->bitmap_font);
            if (s->text_font) dy = -(f32)GetGTextFontAscent(s->text_font);
        }
        // Add the extra half-character on the right after computing the alignment shift
        width += 0.5f * (GetFontTextWidth(s->bitmap_font, "X") + 1);
        int b = s->on_offset_x;
        int a = s->off_offset_x;
        left = StyleMinimum(left, (x + dx) + (b < a ? b : a));
        right = StyleMaximum(right, (width + (x + dx)) + (b > a ? b : a));
        int lowerOffset = s->on_offset_y;
        int upperOffset = s->off_offset_y;
        top = StyleMinimum(top, (y + dy) + (lowerOffset < upperOffset ? lowerOffset : upperOffset));
        bottom = StyleMaximum(bottom, (height + (y + dy)) + (lowerOffset > upperOffset ? lowerOffset : upperOffset));
    }
    *outLeft = left;
    *outRight = right;
    *outTop = top;
    *outBottom = bottom;
}

// Index of the cursor position (0 to length) nearest the target point by taxicab distance, for click-to-place.
int FindNearestCharacterIndex(int style, const char* text, int targetX, int targetY) {
    int bestIndex = 0;
    int bestDistance = -1;
    for(int i=0;i==0||text[i-1];i++) {
        int x, y;
        CalculateTextCursorPosition(style, text, i, &x, &y);
        int distance = abs(x - targetX) + abs(y - targetY);
        if (bestDistance < 0 || distance < bestDistance) {
            bestIndex = i;
            bestDistance = distance;
        }
    }
    return bestIndex;
}

// Cursor position after up to n bytes. Each byte adds width except a newline, which drops a line and resets x.
void CalculateTextCursorPosition(int style, const char* text, int n, int* outX, int* outY) {
    UIStyleRecordFields* s = GetUIStyle(style);
    char ch[2] = {0, 0};
    int x = s->off_offset_x;
    int y = s->off_offset_y;
    for(int i=0;*text && i<n;i++,text++) {
        if ((signed char)*text != 10) {
            ch[0] = *text;
            if (s->TextFont())
                x += (int)CalculateTextWidth(s->TextFont(), ch, 1.0f);
            else if (s->bitmap_font)
                x += GetFontTextWidth(s->bitmap_font, ch);
        } else {
            if (s->TextFont())
                y += GetGTextFontHeight(s->TextFont());
            else if (s->bitmap_font)
                y += GetFontTotalHeight(s->bitmap_font);
            x = s->off_offset_x;
        }
    }
    *outX = x;
    *outY = y;
}

// Width the style needs for the text: the larger of the stamp or image width and the text extent plus offset.
int CalculateStyleTextWidth(int style, const char* text) {
    int flags;
    int left;
    int width;
    int edge;
    int imageWidth;
    int right;
    UIStyleRecordFields* s = GetUIStyle(style);
    imageWidth = 0;
    if (s->stamp)
        imageWidth = GetStampWidth(s->stamp);
    else if (s->image)
        imageWidth = GetImageWidth(s->image);
    if (text) {
        left = 0;
        right = 0;
        width = 0;
        if (s->bitmap_font) width = GetFontTextWidth(s->bitmap_font, text);
        if (s->text_font) {
            f32 scale;
            if (s->height < 1.0f)
                scale = 1.0f;
            else
                scale = s->height / GetGTextFontHeight(s->text_font);
            width = (int)(scale * CalculateTextWidth(s->TextFont(), text, 1.0f));
        }
        flags = s->alignment_flags;
        if (flags & 2)
            left = -width;
        else if (flags & 4)
            left = -width / 2;
        if (flags & 1)
            right = width;
        else if (flags & 4)
            right = width / 2;
        edge = s->on_offset_x;
        if (s->off_offset_x > edge) edge = s->off_offset_x;
        int extent = right + edge - left;
        return imageWidth>extent?imageWidth:extent;
    }
    return imageWidth;
}

// Height the style needs for the text, from the vertical alignment flags, the font metrics and the offsets;
// the larger of that and the stamp or image height.
int CalculateStyleTextHeight(int style, const char* text) {
    UIStyleRecordFields* s = GetUIStyle(style);
    int imageHeight = 0;
    if (s->stamp)
        imageHeight = GetStampHeight(s->stamp);
    else if (s->image)
        imageHeight = GetImageHeight(s->image);
    if (text) {
        int top = 0;
        if (s->bitmap_font) {
            if (s->alignment_flags & 8)
                top = GetFontTotalHeight(s->bitmap_font);
            else if (s->alignment_flags & 16)
                top = GetFontTotalHeight(s->bitmap_font) / 2;
            else if (s->alignment_flags & 32)
                top = GetFontDescentHeight(s->bitmap_font);
            else
                top = 0;
        }
        // A text font overrides the bitmap top extent, even when the alignment gives a top extent of zero.
        if (s->text_font) {
            if (s->alignment_flags & 8) {
                if (s->height < 1.0f)
                    top = GetGTextFontHeight(s->text_font);
                else
                    top = (int)s->height;
            } else if (s->alignment_flags & 16) {
                if (s->height < 1.0f)
                    top = GetGTextFontHeight(s->text_font) / 2;
                else
                    top = (int)(0.5f * s->height);
            } else
                top = 0;
        }
        int bottom = 0;
        if (s->bitmap_font) {
            if (s->alignment_flags & 16)
                bottom = GetFontTotalHeight(s->bitmap_font) / 2;
            else if (s->alignment_flags & 32)
                bottom = GetFontAscentHeight(s->bitmap_font);
            else if (s->alignment_flags & 64)
                bottom = GetFontTotalHeight(s->bitmap_font);
            else
                bottom = 0;
        }
        // Scale the lower text extent to the requested height when it is at least one, then use the larger Y offset.
        if (s->text_font) {
            f32 scale;
            if (s->height < 1.0f)
                scale = 1.0f;
            else
                scale = s->height / GetGTextFontHeight(s->text_font);
            if (s->alignment_flags & 16)
                bottom = (int)(scale * GetGTextFontHeight(s->TextFont()) / 2.0f);
            else if (s->alignment_flags & 32)
                bottom = (int)(scale * GetGTextFontAscent(s->TextFont()));
            else if (s->alignment_flags & 64)
                bottom = (int)(scale * GetGTextFontHeight(s->TextFont()));
            else
                bottom = 0;
        }
        int extent = top + (bottom + MaxI(s->off_offset_y, s->on_offset_y));
        return imageHeight>extent?imageHeight:extent;
    }
    return imageHeight;
}

// Unused: the older way of drawing labels, lists and text input would draw a frame
// from a stamp. Every stamp name in styles.val selects an art set instead, so no stamp
// would appear. For an image, the game would count the pictures without drawing one.
// Given text, the game would skip the letters if a textured font were present and
// stop with an error if the font were missing.
void DrawStyledCanvasText(int style, int x, int y, const char* text, u32 frame) {
    UIStyleRecordFields* s = GetUIStyle(style);
    u32 onLook = frame & 1;
    if (s->stamp) {
        u32 remainder = frame % GetStampFrameCount(s->stamp);
        DrawStampFrame(s->stamp, x, y, remainder, 0);
    } else if (s->image)
        GetImagePictureCount(s->image);
    if (text && !s->TextFont()) {
        GamePanic("uiStyle: gxFonts no longer exist! use gFonts and Draw3D");
        int height = GetFontTotalHeight(s->bitmap_font);
        int lines = CountCharacterOccurrences((const signed char*)text, 10) + 1;
        if (s->alignment_flags & 16)
            y -= ((lines - 1) * height) / 2;
        else if (s->alignment_flags & 64)
            y -= (lines - 1) * height;
        int i = 0;
        if (lines > 0)
            for (; i < lines; i++) {
                const char* end = strchr(text, 10);
                int n = end ? (end - text) : (int)strlen(text);
                FormatAndDrawText(s->bitmap_font, 0, s->alignment_flags,
                                  x + (onLook ? s->on_offset_x : s->off_offset_x),
                                  y + (onLook ? s->on_offset_y : s->off_offset_y), text, n);
                y += height;
                end = strchr(text, 10);
                text = end;
                if (text) text++;
            }
    }
}

// Passes q as the frame and flag as the initial shadow setting to DrawStyledLabel, which ignores scale.
void DrawStyledText(int style, int x, int y, int depth, int width, int height, const char* text, u32 q, u8 flag,
                    f32 scale) {
    DrawStyledLabel(style, x, y, depth, width, height, scale, text, q, flag);
}

// CalculateScreenPosition for fractional input: the fraction is added back to x and subtracted from y.
void CalculateScreenPositionF(f32* px, f32* py, f32 x, f32 y) {
    CalculateScreenPosition(px, py, (int)x, (int)y);
    *px += x - (int)x;
    *py -= y - (int)y;
}

// a at t = 0, b at t = 1, as a float.
static inline f32 BlendStyleByte(u32 a, u32 b, f32 t) {
    f32 bf = b;
    f32 af = a;
    return Lerp(af, bf, t);
}
// Packs the four interpolated style channels into one color in alpha, red, green, blue order.
static inline u32 PackStyleARGB(u32 alpha, u32 red, u32 green, u32 blue) {
    return ARGB(alpha, red, green, blue);
}
// Blend two ARGB colors channel by channel; t = 0 gives a, 1 gives b.
u32 BlendStyleARGB(u32 a, u32 b, f32 t) {
    return PackStyleARGB(
        (int)BlendStyleByte(a >> 24, b >> 24, t), (int)BlendStyleByte((a >> 16) & 255, (b >> 16) & 255, t),
        (int)BlendStyleByte((a >> 8) & 255, (b >> 8) & 255, t), (int)BlendStyleByte((a >> 0) & 255, (b >> 0) & 255, t));
}

// frame picks the colors: even is the "off" look, odd the "on" look (frame & 1), and 1 also draws the extension art
// and the button picture. Text effects: 1 menu-button glow, 2 drop shadow, 5 and 6 color cycle (5 draws with a white
// outline color).
void DrawStyledLabel(int style, f32 x, f32 y, f32 depth, f32 width, f32 height, f32 unused, const char* text, u32 frame,
                     u8 initialShadow) {
    UIStyleRecordFields* s = GetUIStyle(style);
    u8 alpha = 255;
    f32 glow = 0.0f;
    u32 effectColor = s->foreground_colors[frame];
    u32 onLook = frame & 1;
    if ((onLook ? s->on_text_effect : s->off_text_effect) == 1) GetUIPulseGlow(&alpha, &glow, &effectColor, 0);
    int effect = onLook ? s->on_text_effect : s->off_text_effect;
    u32 cycleColor = 0xFFFFFFFF;
    if (effect == 5 || effect == 6) {
        f32 phase = (f32)fmod((double)(2.0f * M_PI * GetElapsedSeconds()), 3.0f * M_PI);
        f32 t = 1.0f;
        if (phase < M_PI) t = 1.0f - (f32)sin((double)phase);
        if (onLook)
            cycleColor = BlendStyleARGB(s->foreground_colors[3], s->foreground_colors[1], t);
        else
            cycleColor = BlendStyleARGB(s->foreground_colors[2], s->foreground_colors[0], t);
    }
    // Draw the picture: the image, else the art set, else, for the "on" look (odd frames) only, a colored backdrop.
    if (s->image) {
        f32 px, py;
        CalculateScreenPositionF(&px, &py, x, y);
        DrawImageFrame(s->image, frame % GetImagePictureCount(s->image), px, py, 0.0f);
    } else if (s->art) {
        f32 px, py;
        CalculateScreenPositionF(&px, &py, x, y);
        u32 current = frame % CountArtSetPictures(s->art);
        if (s->alignment_flags & 16)
            py += GetArtHeight(s->art, current) / 2.0f;
        else if (s->alignment_flags & 64)
            py += GetArtHeight(s->art, current);
        if (s->alignment_flags & 4)
            px -= (gCurrentUnits.sys.ui.conv + GetPictureWidth(s->art, current)) / 2.0f;
        else if ((s->alignment_flags & 2) && text && s->TextFont()) {
            f32 scale = GetStyleTextScale(s);
            f32 width = CalculateTextWidth(s->TextFont(), text, 1.0f);
            width *= scale;
            px -= width;
        }
        f32 imageWidth = gCurrentUnits.sys.ui.conv + GetPictureWidth(s->art, current);
        f32 imageHeight = GetArtHeight(s->art, current);
        DrawArtPictureRect(s->art, px, py, 0.0f, imageWidth, imageHeight, current, 0xFFFFFFFF);
        switch (effect) {
            case 1: {
                f32 halfGlow = 0.5f * glow;
                DrawArtPictureRect(s->art, px - halfGlow * imageWidth, py + halfGlow * imageHeight, 0.0f,
                                   (1.0f + glow) * imageWidth, (1.0f + glow) * imageHeight, current,
                                   ((u32)alpha << 24) | 0xFFFFFF);
                break;
            }
            default:
                break;
        }
        if (frame == 1) {
            int suffix = s->ext_art;
            if (suffix >= 0) {
                DrawArtPictureRect(s->art, px + GetPictureWidth(s->art, current), py, 0.0f,
                                   GetPictureWidth(s->art, s->ext_art), GetArtHeight(s->art, current),
                                   suffix, 0xFFFFFFFF);
            }
        }
        if (s->button_art && frame == 1) {
            int overlay = s->button_picture;
            DrawArtPictureRect(s->button_art, px + s->button_x, py + s->button_y, 0.0f,
                               GetPictureWidth(s->button_art, s->button_picture),
                               GetArtHeight(s->button_art, overlay), overlay, 0xFFFFFFFF);
        }
    } else if (onLook) {
        f32 px, py;
        CalculateScreenPositionF(&px, &py, x, y);
        if (s->alignment_flags & 16)
            py += height / 2.0f;
        else if (s->alignment_flags & 64)
            py += height;
        if (s->alignment_flags & 4)
            px -= (gCurrentUnits.sys.ui.conv + width) / 2.0f;
        else if (s->alignment_flags & 2)
            px -= gCurrentUnits.sys.ui.conv + width;
        DrawColoredQuad(s->background_colors[frame], px, py, px + width, py - height, depth);
    }
    // Split multiline text on newlines, align vertically, and draw each line with its effect.
    if (text && s->text_font) {
        int lineHeight = GetGTextFontHeight(s->text_font);
        int lines = CountCharacterOccurrences((const signed char*)text, 10) + 1;
        if (s->alignment_flags & 16)
            y -= ((lines - 1) * lineHeight) / 2;
        else if (s->alignment_flags & 64)
            y -= (lines - 1) * lineHeight;
        char line[1024];
        int shadow = initialShadow;
        for(int i=0;i<lines;i++) {
            const char* end = strchr(text, 10);
            int n = end ? (end - text) : (int)strlen(text);
            strncpy(line, text, n);
            line[n] = 0;
            f32 px, py;
            f32 lineX = x + (onLook ? s->on_offset_x : s->off_offset_x);
            f32 lineY = y + (onLook ? s->on_offset_y : s->off_offset_y);
            CalculateScreenPositionF(&px, &py, lineX, lineY);
            int flags = 0;
            u32 color = s->foreground_colors[frame];
            if (s->alignment_flags & kJustLeft) flags |= kJustLeft;
            if (s->alignment_flags & kJustCenter) flags |= kJustCenter;
            if (s->alignment_flags & kJustRight) flags |= kJustRight;
            if (s->alignment_flags & kJustTop) flags |= kJustTop;
            if (s->alignment_flags & kJustMiddle) flags |= kJustMiddle;
            if (s->alignment_flags & kJustBaseline) flags |= kJustBaseline;
            if (s->alignment_flags & kJustBottom) flags |= kJustBottom;
            f32 textZ = 0.0f;
            // Effect 2 forces a shadow, while the default path uses the caller's setting
            switch (effect) {
                case 2:
                    shadow = 1;
                default: {
                    f32 scale = GetStyleTextScale(s);
                    if (shadow)
                        DrawColoredText(line, s->TextFont(), px + 2.0f, py - 2.0f, 0xFF000000, flags, scale, textZ,
                                        1.0f);
                    DrawColoredText(line, s->TextFont(), px, py, color, flags, scale, textZ, 1.0f);
                    break;
                }
                case 1:
                case 4: {
                    f32 scale = GetStyleTextScale(s);
                    DrawColoredText(line, s->TextFont(), px, py, effectColor, flags, scale, textZ, 1.0f);
                    break;
                }
                case 5:
                case 6: {
                    if (effect == 5) SetOutlineColor(-1);
                    f32 scale = GetStyleTextScale(s);
                    DrawColoredText(line, s->TextFont(), px, py, cycleColor, flags, scale, textZ, 1.0f);
                    if (effect == 5) SetDefaultOutlineColor();
                    break;
                }
            }
            y += lineHeight;
            end = strchr(text, 10);
            text = end;
            if (text) text++;
        }
    }
}

// Read styles.val: each "style" node picks a slot by style_index or style_name and overrides the defaults
// (font, size, alignment, "off" and "on" colors, stamp, ext_art, button picture and position).
// Nodes with any other name (styles.val has one, style_0) are skipped; the name test ignores case.
void LoadUIStyleTable(void) {
    UIStyleInputFields defaults = {
        "uifnt.gtx", 25.0f, 20, {0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 4, 0, 0}, 0, 0xFFFFFFFF, 0.0f, 0.0f, 0xFFFFFFFF};
    defaults.off.foreground = 0xFFD6003C;
    defaults.off.foreground_highlighted = 0xFFD6003C;
    defaults.off.background = 0xFF2DC82D;
    defaults.off.background_highlighted = 0xFF2DC82D;
    defaults.on.foreground = 0xFF2D2DC8;
    defaults.on.foreground_highlighted = 0xFF2D2DC8;
    defaults.on.background = 0xFFD6003C;
    defaults.on.background_highlighted = 0xFFD6003C;
    ValueTable* table = TryLoadValueTable("styles.val");
    if (table) {
        ValueNode* node;
        for(int i=0;(node=table->GetChild(i))!=0;i++) {
            if (strcasecmp(node->GetName(), "style") != 0) continue;
            int id;
            if (node->Has("style_index"))
                id = node->GetIntValue("style_index");
            else {
                if (!node->Has("style_name")) {
                    DebugPrint("UI: style table has no style_name, skipping");
                    continue;
                }
                id = LookupStyleValue(node->GetValue("style_name"));
            }
            if (id < 0 || id >= 256) {
                DebugPrint("UI: style %s appears to be invalid, skipping", node->GetString("style_name", "(unnamed)"));
                continue;
            }
            UIStyleInputFields input = defaults;
            input.fontName = node->GetString("font_name", input.fontName);
            input.height = node->GetFloat("font_size", input.height);
            // Missing or unrecognised alignment values fall back to left and top independently of the copied defaults
            int horizontal = 1;
            if (node->Has("horizontal_alignment")) {
                const char* value = node->GetValue("horizontal_alignment");
                if (strcasecmp(value, "left") == 0)
                    horizontal = 1;
                else if (strcasecmp(value, "right") == 0)
                    horizontal = 2;
                else if (strcasecmp(value, "center") == 0)
                    horizontal = 4;
                else
                    DebugPrint("UI: unexpected horizontal alignment '%s', ignoring", value);
            }
            int vertical = 8;
            if (node->Has("vertical_alignment")) {
                const char* value = node->GetValue("vertical_alignment");
                if (strcasecmp(value, "top") == 0)
                    vertical = 8;
                else if (strcasecmp(value, "middle") == 0)
                    vertical = 16;
                else if (strcasecmp(value, "baseline") == 0)
                    vertical = 32;
                else if (strcasecmp(value, "bottom") == 0)
                    vertical = 64;
                else
                    DebugPrint("UI: unexpected vertical alignment '%s', ignoring", value);
            }
            input.alignment_flags = horizontal | vertical;
            ParseUIStyleColors(&input.off, node->FindChild("off"));
            ParseUIStyleColors(&input.on, node->FindChild("on"));
            if (node->Has("stamp")) input.resource = node->GetValue("stamp");
            input.ext_art = node->GetInt("ext_art", input.ext_art);
            input.button_picture = node->GetInt("button", input.button_picture);
            input.button_x = node->GetFloat("button_x", input.button_x);
            input.button_y = node->GetFloat("button_y", input.button_y);
            SetUIStyle(id, &input);
        }
        FreeValueTable(table);
    }
}

// Release every slot that is in use.
void FreeUIStyles(void) {
    UIStyleRecordFields* s = gUIStyles;
    for(int i=0;i<256;i++,s++) {
        if (s->active) ReleaseUIStyleRecord(i);
    }
}

// Style record i of gUIStyles, unchecked; the style queries and draws in this file look styles up with it.
UIStyleRecordFields* GetUIStyle(int i) {return &gUIStyles[i];}

// A style height under 1 means "native font size"; otherwise the font is scaled to that height.
f32 GetStyleTextScale(UIStyleRecordFields* style) {
    if (style->height < 1.0f) return 1.0f;
    return style->height/GetGTextFontHeight(style->TextFont());
}

// Prepare a menu style. Store text and background colors in this order for each set,
// off, on, highlighted off and highlighted on. Opacity values from 1 to 31 become fully
// opaque. For a picture name, try an image for ".img", then an art set for ".art",
// otherwise a stamp. A font name containing ".fnt" selects uifnt.gtx. If the name
// contains ".gtx", load the named font even if ".fnt" also matched. Leave the old
// bitmap font and separate button art empty and discard the requested button picture.
void InitUIStyle(UIStyleRecordFields* style, const UIStyleInputFields* input) {
    style->active = 1;
    style->bitmap_font = 0;
    style->text_font = 0;
    if (strstr(input->fontName, ".fnt")) style->text_font = gTextGetFont("uifnt.gtx");
    const char* font = input->fontName;
    if (strstr(font, ".gtx")) style->text_font = gTextGetFont(font);
    style->height = input->height;
    style->foreground_colors[0] = FixLowColorAlpha(input->off.foreground);
    style->foreground_colors[1] = FixLowColorAlpha(input->on.foreground);
    style->foreground_colors[2] = FixLowColorAlpha(input->off.foreground_highlighted);
    style->foreground_colors[3] = FixLowColorAlpha(input->on.foreground_highlighted);
    style->foreground_colors[4] = FixLowColorAlpha(input->off.text_effect);  // yes, the text_effect word
    style->background_colors[0] = FixLowColorAlpha(input->off.background);
    style->background_colors[1] = FixLowColorAlpha(input->on.background);
    style->background_colors[2] = FixLowColorAlpha(input->off.background_highlighted);
    style->background_colors[3] = FixLowColorAlpha(input->on.background_highlighted);
    style->background_colors[4] = FixLowColorAlpha(input->off.background);
    const char* resource = input->resource;
    style->alignment_flags = input->alignment_flags;
    style->off_text_effect = input->off.text_effect;
    style->on_text_effect = input->on.text_effect;
    style->off_offset_x = input->off.offset_x;
    style->off_offset_y = input->off.offset_y;
    style->on_offset_x = input->on.offset_x;
    style->on_offset_y = input->on.offset_y;
    style->ext_art = input->ext_art;
    style->button_picture = input->button_picture;
    style->button_x = input->button_x;
    style->button_y = input->button_y;
    style->stamp = 0;
    style->image = 0;
    style->art = 0;
    style->button_art = 0;
    if (resource) {
        if (IsImgFileName(resource))
            style->image = gxGetImage(resource);
        else if (IsArtFileName(resource))
            style->art = gArtGet(resource);
        else
            style->stamp = LoadStampWithVersionCheck(resource);
    }
    style->button_picture = -1;
}
// UI style slots that styles.val may name with style_name (gUIStyleNames); other slots, up to 255, are
// given by number (style_index). kStyleMax is LookupStyleValue's result for an unknown name.
// LoadUIStyleTable does not skip it, so a node with an unknown style_name overwrites slot 26.
enum UIStyleId {
    kStyleButton = 0,
    kStyleCheckBox = 1,
    kStyleRadioButton = 2,
    kStyleTrackUiButton = 3,
    kStyleInput = 4,
    kStyleNumeric = 5,
    kStyleCDetect = 6,
    kStyleListBox = 7,
    kStyleLabel = 8,
    kStyleRLabel = 9,
    kStyleMessage = 10,
    kStyleLongMessage = 11,
    kStyleTitle = 12,
    kStyleBigCheckBox = 13,
    kStyleMulti = 14,
    kStyleSpinner = 15,
    kStyleCaretButton2 = 16,
    kStyleCaretButton = 17,
    kStyleButton2 = 18,
    kStyleChallenge = 19,
    kStyleOptions = 20,
    kStyleNameChooser = 21,
    kStyleBthLocked = 22,
    kStyleButtonSmall = 23,
    kStyleEndEveButton = 24,
    kStyleStartScreenButton = 25,
    kStyleMax = 26
};

UIStyleNameFields gUIStyleNames[27] = {
    {kStyleButton, "STYLE_BUTTON"},
    {kStyleCheckBox, "STYLE_CHECKBOX"},
    {kStyleRadioButton, "STYLE_RADIOBUTTON"},
    {kStyleTrackUiButton, "STYLE_TRACKUI_BUTTON"},
    {kStyleInput, "STYLE_INPUT"},
    {kStyleNumeric, "STYLE_NUMERIC"},
    {kStyleCDetect, "STYLE_CDETECT"},
    {kStyleListBox, "STYLE_LISTBOX"},
    {kStyleLabel, "STYLE_LABEL"},
    {kStyleRLabel, "STYLE_RLABEL"},
    {kStyleMessage, "STYLE_MESSAGE"},
    {kStyleLongMessage, "STYLE_LONG_MESSAGE"},
    {kStyleTitle, "STYLE_TITLE"},
    {kStyleBigCheckBox, "STYLE_BIGCHECKBOX"},
    {kStyleMulti, "STYLE_MULTI"},
    {kStyleSpinner, "STYLE_SPINNER"},
    {kStyleCaretButton2, "STYLE_CARET_BUTTON2"},
    {kStyleCaretButton, "STYLE_CARET_BUTTON"},
    {kStyleButton2, "STYLE_BUTTON2"},
    {kStyleChallenge, "STYLE_CHALLENGE"},
    {kStyleOptions, "STYLE_OPTIONS"},
    {kStyleNameChooser, "STYLE_NAMECHOOSER"},
    {kStyleBthLocked, "STYLE_BTH_LOCKED"},
    {kStyleButtonSmall, "STYLE_BUTTON_SMALL"},
    {kStyleEndEveButton, "STYLE_END_EVE_BUTTON"},
    {kStyleStartScreenButton, "STYLE_START_SCREEN_BUTTON"},
    {kStyleMax, "STYLE_MAX_IS_NOT_A_VALID_STYLE"},
};

// Style number for a STYLE_ name (case-insensitive), or kStyleMax when unknown.
int LookupStyleValue(const char* name) {
    const UIStyleNameFields* p = gUIStyleNames;
    for(u32 i=0;i<27;i++,p++) {
        if (strcasecmp(name, p->name) == 0) return gUIStyleNames[i].value;
    }
    return kStyleMax;
}

// Accepts "0xAARRGGBB", "r, g, b" (opaque) or "a, r, g, b"; anything else gives magenta.
u32 ParseUIStyleColor(const char* text) {
    u32 result;
    int c0, c1, c2, c3;
    if (sscanf(text, "0x%x", &result) == 1) return result;
    int n = sscanf(text, "%d, %d, %d, %d", &c0, &c1, &c2, &c3);
    if (n == 3) {
        result = ARGB(0xFF, c0, c1, c2);
    } else if (n == 4)
        result = ARGB(c0, c1, c2, c3);
    else
        result = 0xFFFF00FF;
    return result;
}

// Read one "off" or "on" block: colors, a text_effect name (an unknown name is read as 0x... hex) and an "x,y" offset.
void ParseUIStyleColors(UIStyleBlock* out, ValueNode* node) {
    if (node) {
        if (node->Has("foreground")) out->foreground = ParseUIStyleColor(node->GetValue("foreground"));
        if (node->Has("foreground_highlighted"))
            out->foreground_highlighted = ParseUIStyleColor(node->GetValue("foreground_highlighted"));
        if (node->Has("background")) out->background = ParseUIStyleColor(node->GetValue("background"));
        if (node->Has("background_highlighted"))
            out->background_highlighted = ParseUIStyleColor(node->GetValue("background_highlighted"));
        if (node->Has("text_effect")) {
            const char* value = node->GetValue("text_effect");
            if (strcasecmp(value, "normal") == 0)
                out->text_effect = 0;
            else if (strcasecmp(value, "pulse") == 0)
                out->text_effect = 4;
            else if (strcasecmp(value, "shadow") == 0)
                out->text_effect = 2;
            else if (strcasecmp(value, "menu_button") == 0)
                out->text_effect = 1;
            else if (strcasecmp(value, "color_cycle") == 0)
                out->text_effect = 5;
            else if (strcasecmp(value, "color_cycle_black_outline") == 0)
                out->text_effect = 6;
            else
                out->text_effect = ParseUIStyleColor(value);
        }
        if (node->Has("offset")) sscanf(node->GetValue("offset"), "%d,%d", &out->offset_x, &out->offset_y);
    }
}

extern UIStyleNameFields gUIStyleNames[27];
UIStyleRecordFields gUIStyles[256];
UIStyleRecordFields gDefaultUIStyle;
