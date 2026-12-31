#ifndef GAME_MENUWIDGET_H
#define GAME_MENUWIDGET_H

#include "types.h"

class MenuWidgetBase;
static inline void SetItem(MenuWidgetBase* w, u8 selected, s32 player);

// A menu value widget: an option cycler shown on a menu row (the vptr follows the base data, at +0xC).
// Derived widgets:
// controls' ControlsChoiceFields, popwarn's ValueLabel, setmenu's StringMulti, unitmenu's ValueMulti.
//
// Declarations only: include menuwidget_inl.h in units that also define the inline virtual bodies;
// units including only this header reference the shared vtables without emitting duplicates.
class MenuWidgetBase {
public:
    MenuWidgetBase(u8 ownSelection = 0);  // mroll's ColorPick starts with usesOwnSelection set

    // Row selected: 0 at first, SetItem (the roll call's Refresh) sets it; IsSelected and the key-channel test read it.
    u8 selected;  // offset 0x0
    // Player's controller channel: -1 at first, SetItem gives the roll call slot's; the key-channel test matches it.
    s32 id;    // offset 0x4
    // The roll call car picker uses its own selection for keys and drawing. The color control bypasses this switch.
    u8 usesOwnSelection;  // offset 0x8

    virtual int UsesOwnSelection(void);
    virtual int IsSelected(void);  // returns selected (mroll tests the result as an int)
    virtual int IsSelectedForKeyChannel(void) const;
    virtual int IsConfirmable(void);
};

// Choice provider for MutableMulti. Supplies the current label and controls
// movement to the previous or next choice.
class MenuWidget : public MenuWidgetBase {
public:
    // Starts a choice provider unselected, with player id -1 and selection left to the host.
    MenuWidget(void) {}

    // Ends the choice provider's lifetime without selecting another value or changing the menu cursor.
    virtual ~MenuWidget(void) {}
    virtual const char* Current(void) = 0;  // the label shown for the current value
    virtual void Prev(void) = 0;
    virtual void Next(void) = 0;
    virtual int HasPrevious(void);  // 0x28 (default: always)
    virtual int HasNext(void);      // 0x2C (default: always)
};

// Stores the selection byte and the player's channel id even when the item is unselected.
static inline void SetItem(MenuWidgetBase* w, u8 selected, s32 player) {
    w->selected = selected;
    w->id = player;
}

// Clears selected, sets the id to -1 and records whether the widget uses its own selection.
inline MenuWidgetBase::MenuWidgetBase(u8 ownSelection) {
    selected = 0;
    id = -1;
    usesOwnSelection = ownSelection;
}

#endif
