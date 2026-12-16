#ifndef GAME_MENUCAPTION_H
#define GAME_MENUCAPTION_H

#include "game/menu.h"

// A caption whose text buffer the menu may rewrite (context: the buffer size). Helper name unproven.
static inline MenuItem CaptionItem(const char* name, const char* text, CaptionContext context) {
    return MenuItem(context, name, text);
}

#endif
