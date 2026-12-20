#ifndef GAME_MENUWIDGET_INL_H
#define GAME_MENUWIDGET_INL_H

#include "game/menuwidget.h"

extern "C" {
// Inline bodies of the menu widget base virtuals (see menuwidget.h for who includes this and why).
int GetLastKeyChannel(void);
}

inline int MenuWidgetBase::UsesOwnSelection(void) { return flag8; }

inline int MenuWidgetBase::IsSelected(void) { return selected; }

inline int MenuWidgetBase::IsSelectedForKeyChannel(void) const {
    return selected != 0 && id == GetLastKeyChannel();
}

inline int MenuWidgetBase::IsConfirmable(void) { return 1; }

inline int MenuWidget::HasPrevious(void) { return 1; }

inline int MenuWidget::HasNext(void) { return 1; }

#endif
