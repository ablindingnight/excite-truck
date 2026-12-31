#ifndef GAME_MENUWIDGET_INL_H
#define GAME_MENUWIDGET_INL_H

#include "game/menuwidget.h"

// Inline bodies of the menu widget base virtuals (see menuwidget.h for who includes this and why).
int GetLastKeyChannel(void);

inline int MenuWidgetBase::UsesOwnSelection(void) { return usesOwnSelection; }

inline int MenuWidgetBase::IsSelected(void) { return selected; }

// Requires a selected item whose id matches the last key's channel. Skips the channel lookup if unselected.
inline int MenuWidgetBase::IsSelectedForKeyChannel(void) const {
    return selected != 0 && id == GetLastKeyChannel();
}

// Allows every row to confirm, so the two row types leave the decision to the list's active flag.
inline int MenuWidgetBase::IsConfirmable(void) { return 1; }

// Allows a left step even at the first choice unless the provider supplies a lower limit.
inline int MenuWidget::HasPrevious(void) { return 1; }

// Allows a right step without testing the choice count. Bounded providers override this at the last item.
inline int MenuWidget::HasNext(void) { return 1; }

#endif
