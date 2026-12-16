#ifndef GAME_UISTYLE_H
#define GAME_UISTYLE_H
// Input contract read by the native-matching style producer. Unknown fields remain unnamed.
struct UIStyleInputFields {
    const char* fontName; float height; unsigned long alignment_flags;
    unsigned long words0C[11];
    unsigned long on_text_effect,on_offset_x,on_offset_y;
    const char* resource; unsigned long button_picture; float button_x,button_y; unsigned long ext_art;
};
typedef char UIStyleInputSize88[sizeof(UIStyleInputFields)==0x58?1:-1];
// uistyle.cpp's functions, as it defines them.
#include "game/common.h"
#ifdef __cplusplus
extern "C" {
#endif

void DrawStyledText(int style,int x,int y,int depth,int width,int height,const char* text,u32 q,u8 flag,f32 scale);

#ifdef __cplusplus
}
#endif

extern "C" void DrawStyledLabel(int style,f32 x,f32 y,f32 depth,f32 width,f32 height,f32 unused,const char* text,u32 frame,u8 initialShadow);

#ifdef __cplusplus
extern "C" {
#endif

void CalculateTextBounds(int style, const char* text, f32 x, f32 y, f32* outLeft, f32* outTop, f32* outRight, f32* outBottom);
void CalculateTextCursorPosition(int style, const char* text, int n, int* outX, int* outY);
void ConvertTextRect(int style, const char* text, int x, int y, int* a, int* b, int* c, int* d);
int GetUIStyleFlags(int i);
void ReleaseUIStyleRecord(int i);
int AllocUIStyle(const UIStyleInputFields* input);
int CalculateStyleTextHeight(int style, const char* text);
int CalculateStyleTextWidth(int style, const char* text);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif

void DrawStyledTextWithEffects(int style, int x, int y, const char* text, u32 frame);
int FindNearestCharacterIndex(int style, const char* text, int targetX, int targetY);
int GetStyleMargin(int i, int axis, int mode);
f32 GetStyledTextWidth(int i, const char* text);
void InitUIStyles(void);
void UIStyleEnd(void);
#ifdef __cplusplus
}
#endif

#endif
