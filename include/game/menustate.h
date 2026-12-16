#ifndef GAME_MENUSTATE_H
#define GAME_MENUSTATE_H

#include "game/common.h"

struct gxCanvas;
struct gArtSet;

class MenuState;
extern "C" void MarkParentWidgetDirty(MenuState*);

// The handler interface: all pure apart from the empty destructor, and novtable (no table in any retail unit and
// no vptr store in MenuState's constructor or destructor).
class __declspec(novtable) IMenuState {
public:
    virtual ~IMenuState(void) = 0;
    virtual void Enter(void) = 0;
    virtual void Exit(void) = 0;
    virtual void Unk14(void) = 0;
    virtual void Changed(int key, void* value) = 0;
    virtual void Update(void) = 0;
    virtual void Unk20(void) = 0;
    virtual void DrawCanvas(gxCanvas*) = 0;
    virtual void Draw(void) = 0;
    virtual void Unk2C(void) = 0;
    virtual void PressPrimary(int x, int y) = 0;
    virtual void ReleasePrimary(int x, int y) = 0;
    virtual void PointerMove(int x, int y) = 0;
    virtual void PressSecondary(int x, int y) = 0;
    virtual void ReleaseSecondary(int x, int y) = 0;
    virtual void OnHover(void) = 0;
    virtual void OnUnhover(void) = 0;
    virtual void OnFocus(void) = 0;
    virtual void OnBlur(void) = 0;
    virtual gArtSet* CursorImage(void) = 0;
    virtual int Key(int key) = 0;
    virtual int CanFocus(void) = 0;
};

inline IMenuState::~IMenuState(void) {}

// A menu widget's handler state. Menu items of type 5 point at one; derived handlers override the slots they need.
// The whole class is header-inline: every unit that builds a derived handler emits its own weak copy of this table
// and of the default slots it inherits. The linker keeps the first copy in link order, which is uiapi's (the table
// at 0x8033D618 and the functions at 0x802153A0 / 0x80215CA0..); the later units' copies of the TABLE keep their
// space and stay zero-filled in the DOL (the 0x60 zero block in each of those units' .data).
// The constructor clears the widget before each derived constructor stores its vptr.
class MenuState : public IMenuState {
public:
    MenuState(void) { widget = 0; }
protected:
    MenuState(int) {}  // no widget-link clear: InitializedMenuState and StatsPage clear it themselves (overload unproven)
public:
    virtual ~MenuState(void) {}
    virtual void Enter(void) {}   // 0x0C
    virtual void Exit(void) {}    // 0x10
    virtual void Unk14(void) {}
    virtual void Changed(int key, void* value) { MarkParentWidgetDirty(this); }  // 0x18: a property changed (UICustom::PropertyChanged forwards here)
    virtual void Update(void) {}  // 0x1C
    virtual void Unk20(void) {}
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
    s32 h;      // offset 0x10
    int widget;  // offset 0x14, a UIWidget* (as a pointer, chalpath inlines its nodes differently)
};

// Initializes the inherited widget link before derived members; class name unproven.
class __declspec(novtable) InitializedMenuState : public MenuState {
public:
    InitializedMenuState(void) : MenuState(0) { widget = 0; }
};

#endif
