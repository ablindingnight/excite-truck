#ifndef UICONTEXT_H
#define UICONTEXT_H
// Drawing state for art, text and widgets. See uictx.cpp for the stack and its ownership rules.
#include "game/common.h"
#include "game/math_types.h"
// The name is the game's: uictx.cpp's pool tag "UIContext::pool".
class UIContext {
public:
    static void* operator new(unsigned long size, const char* tag);
    static void operator delete(void* p);
    ValMatrix xf;  // CombineUIContexts multiplies the rotations but adds the positions directly.
    // Multiplies the alpha byte of the draw color. Combined contexts multiply both factors.
    float alpha;
    // DrawText2D uses this for line height and Multi uses it for arrow height.
    float height_scale;
    // Scales art about its centre and multiplies the measured text width.
    float scale;
};
typedef char UIContextSize60[sizeof(UIContext) == 60 ? 1 : -1];

// Push borrows the mutable context until pop; the producer stores this pointer, not a copy.
void AppendNodeToUIList(UIContext*);
void PopUIContext(void);
UIContext* GetTopUIContext(void);
UIContext* CreateUIContext(const ValMatrix* xform, float alpha = 1.0f);
void DeleteUIContext(UIContext*);
UIContext* CreateIdentityUIContext(void);
// Either input may alias out; the producer explicitly handles those cases.
void CombineUIContexts(UIContext* out, const UIContext* l, const UIContext* r);

void UIContextBegin(void);
void UIContextEnd(void);

#endif
