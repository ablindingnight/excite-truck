#ifndef GAME_OVLAYOUT_H
#define GAME_OVLAYOUT_H
// Load race display layouts, position and draw their text and pictures, and prepare Tutorial help pages.
// Unused: the editor screen would do nothing and leave all keys unhandled.
#include "game/common.h"

#include "game/ilayout.h"

ILayout* LoadOverlayLayout(const char* name);
IOverlayCmd* CreateOverlayLayoutCmd(ILayout* layout, ValueNode* desc);
f32 GetTextElemWidth(const TextElem* item, const char* text);
void DrawTextElementf(TextElem* item, const char* fmt, ...);
void DrawLayoutTextF(ILayout* layout, const char* name, const char* fmt, ...);
void PrintTextElem(TextElem* item, const char* fmt, ...);
void PrintLayoutText(ILayout* layout, const char* name, const char* fmt, ...);
void DrawLayoutArtByName(ILayout* layout, const char* box, const char* set, int part);
void DrawLayoutArt(ILayout* layout, const char* box, gArtSet* art, int part);
u32 LerpPackedColor(u32 a, u32 b, f32 t);
void DrawOverlayArc(f32 x, f32 y, f32 w, f32 h, u32 color, int segs, f32 start, f32 step, s32 tex, f32 u0,
                 f32 v0, f32 u1, f32 v1);
void LayoutToScreenPos(f32* ox, f32* oy, f32 x, f32 y, int just);
void OvEditModeDraw(void);
int OvEditModeKey(int key);
void OvEditModeUpdate(void);
void OvEditModeEnter(void);
void OvEditModeLeave(void);

#endif
