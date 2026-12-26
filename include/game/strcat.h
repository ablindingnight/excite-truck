#ifndef GAME_STRCAT_H
#define GAME_STRCAT_H
// Bounded string append built on SafeStrCopy.
#include "game/strcopy.h"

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
