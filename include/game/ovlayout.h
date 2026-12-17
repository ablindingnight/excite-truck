#ifndef GAME_OVLAYOUT_H
#define GAME_OVLAYOUT_H
// ovlayout.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
#include "game/ilayout.h"

#ifdef __cplusplus
class IOverlayCmd;
#endif
extern "C" {
ILayout* LoadOverlayLayout(const char* name);

void DrawTextElementf(TextElem* item, const char* fmt, ...);
void PrintTextElem(TextElem* item, const char* fmt, ...);
f32 GetTextElemWidth(const TextElem* item, const char* text);
void InterpolateTextElement(TextElem* out, const TextElem* from, const TextElem* to, f32 t);
void DrawBlendedTextElement(const TextElem* orig, const TextElem* item, f32 t, const char* fmt, ...);
void DrawBlendedColoredTextElement(const TextElem* orig, const TextElem* item, f32 t, const char* fmt, ...);
void DrawLayoutTextF(ILayout* layout, const char* name, const char* fmt, ...);
void PrintLayoutText(ILayout* layout, const char* name, const char* fmt, ...);

void DrawLayoutArtByName(ILayout* layout, const char* box, const char* set, int part);
void DrawLayoutArt(ILayout* layout, const char* box, gArtSet* art, int part);
void DrawGartElemSolid(const GartElem* elem);
void DrawGartElemBox(const GartElem* elem, u32 color);
void DrawOverlayBox(const GartElem* elem, u32 color, gArtSet* art);
void ScaleArtElemAroundCenter(ArtElem* art_elem, f32 scale);
void DrawLerpedArtElem(const ArtElem* from, const ArtElem* to, u32 c0, u32 c1, s32 tex, f32 t);
#endif

u32 LerpPackedColor(u32 a, u32 b, f32 t);
void LayoutToScreenPos(f32* ox, f32* oy, f32 x, f32 y, int just);
void DrawOverlayArc(f32 x, f32 y, f32 w, f32 h, u32 color, int segs, f32 start, f32 step, s32 tex, f32 u0,
                 f32 v0, f32 u1, f32 v1);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
IOverlayCmd* CreateOverlayLayoutCmd(ILayout* layout, ValueNode* desc);
void OvEditModeDraw(void);
void OvEditModeEnter(void);
int OvEditModeKey(int key);
void OvEditModeLeave(void);
void OvEditModeUpdate(void);
#ifdef __cplusplus
}
#endif

#endif
