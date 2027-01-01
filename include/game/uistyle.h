#ifndef GAME_UISTYLE_H
#define GAME_UISTYLE_H
// Colors, text effect and position for a menu control's "off" or "on" appearance.
// The control can supply these settings directly or use styles.val, where the position
// adjustment gives the horizontal shift first and the vertical shift second.
struct UIStyleBlock {
    // Store off and on text colors first, followed by their highlighted versions.
    // Background colors follow the same order, with the off color repeated fifth.
    // A menu column uses one highlight color for both text states and stores its
    // horizontal alignment shift in place of both highlighted background colors.
    // In the stored colors, opacity values from 1 through 31 become fully opaque.
    unsigned long foreground, foreground_highlighted, background, background_highlighted;
    // text_effect can be an effect or a color. Column puts its vertical offset here.
    // MutableMulti adds the on block's offset_x to the arrow base X.
    // MutableMulti subtracts the on block's offset_y from the arrow Y.
    unsigned long text_effect, offset_x, offset_y;
};
// Input contract read by the style producer.
struct UIStyleInputFields {
    const char* fontName;  // A name containing ".fnt" selects uifnt.gtx. A ".gtx" match then loads the given name.
    float height;  // Font size from font_size or CustomText scale. Column and CustomMulti leave it zero.
    // The file loader replaces 20 with parsed flags, defaulting to left and top. Widgets set flags directly.
    unsigned long alignment_flags;
    // The style's "off" node in styles.val (even frames); widgets that build their own style (Column...) set it.
    UIStyleBlock off;  // offset 0x0C
    // The style's "on" node (odd frames), filled the same way; widgets that build their own style set it.
    UIStyleBlock on;   // offset 0x28
    // For a non-null stamp name, try .img first, then .art. If neither matches, call LoadStampWithVersionCheck.
    const char* resource;
    // The "button" value is copied into the style, then overwritten with -1 in InitUIStyle.
    unsigned long button_picture;
    // button_x would shift the picture on frame 1, but InitUIStyle leaves button_art null.
    // button_y would be added to py on frame 1. The null button_art skips that draw.
    float button_x, button_y;
    // For art sets, frame 1 requests the picture at px + current picture width if ext_art as an int is nonnegative.
    unsigned long ext_art;
};
// Horizontal flags precede vertical flags in alignment_flags and the text flags passed on by the style.
// The names come from the justify table in ovlayout.
enum UIJustBits {
    kJustLeft = 0x1,
    kJustRight = 0x2,
    kJustCenter = 0x4,
    kJustTop = 0x8,
    kJustMiddle = 0x10,
    kJustBaseline = 0x20,
    kJustBottom = 0x40,
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char UIStyleInputSize88[sizeof(UIStyleInputFields) == 0x58 ? 1 : -1];
#endif
// uistyle.cpp's functions, as it defines them.
#include "game/common.h"

void InitUIStyles(void);
void UIStyleEnd(void);
int AllocUIStyle(const UIStyleInputFields* input);
void ReleaseUIStyleRecord(int i);
int GetUIStyleFlags(int i);
f32 GetStyledTextWidth(int i, const char* text);
int GetStyleTextOffset(int i, int axis, int frame);
void ConvertTextRect(int style, const char* text, int x, int y, int* a, int* b, int* c, int* d);
void CalculateTextBounds(int style, const char* text, f32 x, f32 y, f32* outLeft, f32* outTop, f32* outRight,
                         f32* outBottom);
int FindNearestCharacterIndex(int style, const char* text, int targetX, int targetY);
void CalculateTextCursorPosition(int style, const char* text, int n, int* outX, int* outY);
int CalculateStyleTextWidth(int style, const char* text);
int CalculateStyleTextHeight(int style, const char* text);
void DrawStyledCanvasText(int style, int x, int y, const char* text, u32 frame);
void DrawStyledText(int style, int x, int y, int depth, int width, int height, const char* text, u32 q, u8 flag,
                    f32 scale);
void DrawStyledLabel(int style, f32 x, f32 y, f32 depth, f32 width, f32 height, f32 unused, const char* text, u32 frame,
                     u8 initialShadow);

#endif
