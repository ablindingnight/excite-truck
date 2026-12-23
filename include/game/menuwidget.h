#ifndef GAME_MENUWIDGET_H
#define GAME_MENUWIDGET_H

#include "types.h"

class MenuWidgetBase;
static inline void SetItem(MenuWidgetBase* w, u8 selected, s32 player);

// A menu value widget: an option cycler shown on a menu row (the vptr follows the base data, at +0xC).
// MenuWidgetBase's virtuals UsesOwnSelection..IsConfirmable (__vt__14MenuWidgetBase, 0x8033D750) and
// MenuWidget's
// HasPrevious/HasNext are the weak copies uiapi.cpp emits after its __sinit (IsSelectedForKeyChannel is const); __vt__10MenuWidget is at 0x8033D720. Derived widgets:
// controls' ControlsChoiceFields, popwarn's ValueLabel, setmenu's StringMulti, unitmenu's ValueMulti.
//
// Declarations only: include menuwidget_inl.h in units that also define the inline virtual bodies;
// units including only this header reference the shared vtables without emitting duplicates.
class MenuWidgetBase {
public:
    MenuWidgetBase(u8 f8 = 0);  // mroll's ColorPick starts with flag8 set

    u8 selected;  // offset 0x0
    s32 id;    // offset 0x4
    u8 flag8;  // offset 0x8

    virtual int UsesOwnSelection(void);
    virtual int IsSelected(void);  // returns selected (mroll tests the result as an int)
    virtual int IsSelectedForKeyChannel(void) const;
    virtual int IsConfirmable(void);
};

class MenuWidget : public MenuWidgetBase {
public:
    MenuWidget(void) {}

    virtual ~MenuWidget(void) {}
    virtual const char* Current(void) = 0;  // the label shown for the current value
    virtual void Prev(void) = 0;
    virtual void Next(void) = 0;
    virtual int HasPrevious(void);  // 0x28 (default: always)
    virtual int HasNext(void);      // 0x2C (default: always)
};

static inline void SetItem(MenuWidgetBase* w, u8 selected, s32 player) {
    w->selected = selected;
    w->id = player;
}

inline MenuWidgetBase::MenuWidgetBase(u8 f8) {
    selected = 0;
    id = -1;
    flag8 = f8;
}

#endif
