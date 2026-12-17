#ifndef GAME_MENUWIDGET_INL_H
#define GAME_MENUWIDGET_INL_H

#include "game/menuwidget.h"

extern "C" {
// Inline bodies of the menu widget base virtuals (see menuwidget.h for who includes this and why).
int GetLastKeyChannel(void);
}

inline int MenuWidgetBase::vf08(void) { return flag8; }

inline int MenuWidgetBase::IsSelected(void) { return selected; }

inline int MenuWidgetBase::IsSelectedForKeyChannel(void) const {
    int result = 0;
    if (selected != 0 && id == GetLastKeyChannel()) {
        result = 1;
    }
    return result;
}

inline int MenuWidgetBase::vf14(void) { return 1; }

inline int MenuWidget::HasPrevious(void) { return 1; }

inline int MenuWidget::HasNext(void) { return 1; }

#endif
