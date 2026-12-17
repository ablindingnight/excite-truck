#ifndef UICONTEXT_H
#define UICONTEXT_H
// The UI draw context (uictx.cpp produces it; widgets/gtext/uidraw/widgetwin read it). Layout from the matched
// producer; the scalar at 0x34 is still unnamed and distinct from scale at 0x38.
#include "game/common.h"
#include "game/math_types.h"
class UIContext {
public:
 static void* operator new(unsigned long size,const char* tag);
 static void operator delete(void* p);
 ValMatrix xf;
 float alpha;
 float height_scale;
 float scale;
};
typedef char UIContextSize60[sizeof(UIContext)==60?1:-1];
extern "C" {
// Push borrows the mutable context until pop; the producer stores this pointer, not a copy.
void AppendNodeToUIList(UIContext*);
void PopUIContext(void);
UIContext* GetTopUIContext(void);
UIContext* CreateUIContext(const ValMatrix* xform,float alpha);
void DeleteUIContext(UIContext*);
UIContext* CreateIdentityUIContext(void);
// Either input may alias out; the producer explicitly handles those cases.
void CombineUIContexts(UIContext* out,const UIContext* l,const UIContext* r);
}

#ifdef __cplusplus
void UIContextBegin(void);
#endif

#ifdef __cplusplus
void UIContextEnd(void);
#endif

#endif
