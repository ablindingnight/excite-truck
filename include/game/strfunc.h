#ifndef GAME_STRFUNC_H
#define GAME_STRFUNC_H
// Builds file names and display text, prepares truck effect names and compares names.

#include <string.h>

// Whether two names are the same, ignoring case.
inline int SameName(const char* a, const char* b) { return strcasecmp(a, b) == 0; }

// Writes the text before checking whether it fits. Stops the game if the text and final zero do not fit.
void SafeSprintf(char* buf, int size, const char* fmt, ...);
// Copies an effect name with underscores in place of spaces, keeping room for the final zero.
void CopyWithUnderscores(char* dst, int size, const char* src);

#endif
