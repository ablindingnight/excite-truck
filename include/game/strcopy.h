#ifndef GAME_STRCOPY_H
#define GAME_STRCOPY_H

// The game's bounded string copy: copies src into dst up to and including the terminator, but writes at most n
// bytes; when the limit is hit the last byte written becomes the terminator. Retail has an out-of-line copy in
// vmem (CopyStringWithLimit, called from res); the shared inline replaces the former private copies.
// d and left are the working cursor and remaining count. Helper name unproven.
inline void SafeStrCopy(char* dst, const char* src, int n) {
    char* d = dst;
    int left = n;
    while ((*d++ = *src++) != 0) {
        if (--left <= 0) {
            d[-1] = 0;
            return;
        }
    }
}

#endif
