#ifndef GAME_MENUCAPTION_H
#define GAME_MENUCAPTION_H
// Header-only inline CaptionItem helper that builds a type-3 menu text/caption row for a MenuDesc table.
// Used by 18 menu screen units (achview, carpick, chalpath, evpath, garage, mcdialog, etc.).

#include "game/menu.h"

// A nonzero size gives the capacity of a text buffer the menu may rewrite.
static inline MenuItem CaptionItem(const char* name, const char* text, size_t size) {
    return MenuItem(name, 3, text, *(int*)&size, 0);
}

#endif
