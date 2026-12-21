#ifndef GAME_STRCAT_H
#define GAME_STRCAT_H
// Bounded string append built on SafeStrCopy (used by carmodel, keyboard, locale, res, tevbink, uianime).
#include "game/strcopy.h"

/* Helper name unproven */
static inline void StrNCat(char* d, const char* s, int n) {
    while (*d) {
        n--;
        d++;
    }
    if (n > 0) {
        SafeStrCopy(d, s, n);
    }
}

#endif
