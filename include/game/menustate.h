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

// A menu widget's handler state. Menu items of type 5 point at one; derived handlers override the slots they need.
// The constructor clears the widget before each derived constructor stores its vptr.
// The class name is the game's own: GetGroup's panic text calls it UICustomControl::GetGroup.
class UICustomControl {
public:
    // Starts detached and leaves the rectangle for the host widget to supply when it links the control.
    UICustomControl(void) { widget = 0; }
    // Leaves the host widget alone when the menu handler is destroyed.
    virtual ~UICustomControl(void) {}
    // Does no work on window open unless the menu control overrides this entry hook.
    virtual void Enter(void) {}   // 0x0C
    // Keeps control state intact when its window closes unless a handler overrides Exit.
    virtual void Exit(void) {}    // 0x10
    // Makes no further changes after the host widget joins a window and group.
    virtual void OnAddedToWindow(void) {}
    // Ignores the property key and value and marks the attached widget dirty only if it is shown.
    virtual void Changed(int key, void* value) {
        MarkDirty();
    }  // 0x18: a property changed (UICustom::PropertyChanged forwards here)
    // Adds no control logic to the active widget's property and fade update.
    virtual void Update(void) {}  // 0x1C
    // Leaves background ticking to the host widget's fade logic.
    virtual void UpdateBackground(void) {}
    // Unused canvas hook. Ignores the supplied canvas and paints no rectangle.
    virtual void DrawCanvas(gxCanvas*) {}  // 0x24: draw hook, given the canvas (UICustomHandler fills its rect)
    // Draws no control content in the current animation context. Derived controls supply their own drawing.
    virtual void Draw(void) {}    // 0x28
    // Unused Slot30 callback. Returns without changing the control.
    virtual void Unk2C(void) {}
    // Ignores the primary press coordinates. The event queue never delivers a press to the window.
    virtual void PressPrimary(int x, int y) {}
    // Would leave the captured control unchanged on primary release. No release event is queued.
    virtual void ReleasePrimary(int x, int y) {}
    // Ignores window-relative coordinates. Windows refresh the pointer at (0, 0) without queued movement.
    virtual void PointerMove(int x, int y) {}
    // Takes no action at the secondary press position. No queued press reaches this handler.
    virtual void PressSecondary(int x, int y) {}
    // Ignores the secondary release position. The empty event queue never sends this to a captured control.
    virtual void ReleaseSecondary(int x, int y) {}
    // Adds nothing after the widget sets hover. Opening or restoring a window tests the fixed pointer at (0, 0).
    virtual void OnHover(void) {}
    // Adds nothing after the widget clears hover. A window refresh can change the target without a pointer move.
    virtual void OnUnhover(void) {}
    // Unused focus notification. Custom controls decline focus, and this default would make no further changes.
    virtual void OnFocus(void) {}
    // Unused blur hook. The window has no focused custom control to notify when focus moves away.
    virtual void OnBlur(void) {}
    // Returns no cursor art, even when this control is the window's hover target.
    virtual gArtSet* CursorImage(void) { return 0; }
    // Leaves every key unhandled so the host falls back to UIWidget's key handler.
    virtual int Key(int key) { return 0; }   // 0x58
    // Declines keyboard focus for custom controls. The shipped handlers inherit this answer.
    virtual int CanFocus(void) { return 0; }

    void Finish(int result);

    void WatchValue(int key, void* value, int size);
    int GetGroup(void);  // the game's own name (its panic text)
    void MarkDirty(void);
    // Left edge in layout pixels, from the widget's desc; MoveTo changes it.
    s32 x;      // offset 0x4
    // Top edge in layout pixels, from the widget's desc; MoveTo changes it.
    s32 y;      // offset 0x8
    // Width in layout pixels (the desc's dx); fixed after construction.
    s32 w;      // offset 0xC
    int X(void) const { return x; }
    int Y(void) const { return y; }
    int W(void) const { return w; }
    int H(void) const { return h; }
    // Height in layout pixels (the desc's dy); fixed after construction.
    s32 h;      // offset 0x10
    // Back pointer to the UI widget that hosts this control. WatchValue and GetGroup need it to be attached.
    UIWidget* widget;  // offset 0x14
};

// Draws a localized string in the state's rectangle, offset by dx, dy (contmenu, uioptions).
static inline void DrawText(const UICustomControl& menu, int style, int dx, int dy, const char* key, int color) {
    DrawStyledText(style, menu.X() + dx, menu.Y() + dy, 0, menu.W(), menu.H(), GetLocalizedString(key), color, 0, 1.0f);
}

#endif
