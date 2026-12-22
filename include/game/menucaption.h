#ifndef GAME_MENUCAPTION_H
#define GAME_MENUCAPTION_H

#include "game/menu.h"

// A nonzero size gives the capacity of a text buffer the menu may rewrite. Helper name unproven.
static inline MenuItem CaptionItem(const char* name, const char* text, size_t size) {
    // The shipped game reads the buffer size back from memory as an int.
    return MenuItem(name, 3, text, *(int*)&size, 0);
}

#endif
