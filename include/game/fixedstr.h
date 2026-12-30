#ifndef GAME_FIXEDSTR_H
#define GAME_FIXEDSTR_H
// Fixed-capacity character buffer template (used by awards and betarace).
#include "game/common.h"
#include "game/strcopy.h"

// A fixed-size string; new ones read "zzz" until they are filled in.
template <int N>
struct FixedStr {
    // Writes three 'z' bytes and a terminator. Leaves any bytes after s[3] untouched.
    FixedStr(void) {
        memset(s, 'z', 3);
        s[3] = 0;
    }
    // Copies into the fixed buffer, truncating to fit the terminating zero within N bytes.
    void Set(const char* t) { SafeStrCopy(s, t, N); }
    const char* Get(void) const { return s; }
    char s[N];
};

#endif
