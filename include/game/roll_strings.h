#ifndef GAME_ROLL_STRINGS_H
#define GAME_ROLL_STRINGS_H

#include "game/statbar.h"
#include "game/strcopy.h"

// Writes the displayed name of car colour `color` (0-based) into buf; garage and mroll share it. Weak strings come out
// in reverse definition order, so this follows statbar.h.
inline void GetColorName(char* buf, int size, int color) {  /* Helper name unproven */
    SafeSprintf(buf, size, "UICar:COLOR%d", color + 1);
    const char* text = GetLocalizedString(buf);
    SafeStrCopy(buf, text, size);
}

#endif
