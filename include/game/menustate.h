#ifndef GAME_MENUSTATE_H
#define GAME_MENUSTATE_H

// Base handler state for menu widgets (used by popwarn, carpick, garage, and other menus).
#include "game/common.h"
#include "game/locale.h"
#include "game/uistyle.h"

struct gxCanvas;
struct gArtSet;

class UICustomControl;
class UIWidget;

void MarkParentWidgetDirty(UICustomControl* self);

// A menu widget's handler state. Menu items of type 5 point at one; derived handlers override the slots they need.
// The whole class is header-inline: every unit that builds a derived handler emits its own weak copy of this table
// and of the default slots it inherits. The linker keeps the first copy in link order, which is uiapi's (the table
// at 0x8033D618 and the functions at 0x802153A0 / 0x80215CA0..); the later units' copies of the table stay
// zero-filled.
// The constructor clears the widget before each derived constructor stores its vptr.
// The class name is the game's own: GetControlGroup's panic text calls it UICustomControl::GetGroup.
class UICustomControl {
public:
    UICustomControl(void) { widget = 0; }
    virtual ~UICustomControl(void) {}
    virtual void Enter(void) {}   // 0x0C
    virtual void Exit(void) {}    // 0x10
    virtual void OnAddedToWindow(void) {}
    virtual void Changed(int key, void* value) {
        MarkParentWidgetDirty(this);
    }  // 0x18: a property changed (UICustom::PropertyChanged forwards here)
    virtual void Update(void) {}  // 0x1C
    virtual void UpdateBackground(void) {}
    virtual void DrawCanvas(gxCanvas*) {}  // 0x24: draw hook, given the canvas (UICustomHandler fills its rect)
    virtual void Draw(void) {}    // 0x28
    virtual void Unk2C(void) {}
    virtual void PressPrimary(int x, int y) {}
    virtual void ReleasePrimary(int x, int y) {}
    virtual void PointerMove(int x, int y) {}
    virtual void PressSecondary(int x, int y) {}
    virtual void ReleaseSecondary(int x, int y) {}
    virtual void OnHover(void) {}
    virtual void OnUnhover(void) {}
    virtual void OnFocus(void) {}
    virtual void OnBlur(void) {}
    virtual gArtSet* CursorImage(void) { return 0; }
    virtual int Key(int key) { return 0; }   // 0x58
    virtual int CanFocus(void) { return 0; }

    void Finish(int result);

    s32 x;      // offset 0x4
    s32 y;      // offset 0x8
    s32 w;      // offset 0xC
    int X(void) const { return x; }
    int Y(void) const { return y; }
    int W(void) const { return w; }
    int H(void) const { return h; }
    s32 h;      // offset 0x10
    UIWidget* widget;  // offset 0x14
};

// Draws a localized string in the state's rectangle, offset by dx, dy (contmenu, uioptions).
static inline void DrawText(const UICustomControl& menu, int style, int dx, int dy, const char* key, int color) {
    DrawStyledText(style, menu.X() + dx, menu.Y() + dy, 0, menu.W(), menu.H(), GetLocalizedString(key), color, 0, 1.0f);
}

#endif
