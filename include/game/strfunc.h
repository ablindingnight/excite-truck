#ifndef GAME_STRFUNC_H
#define GAME_STRFUNC_H
// strfunc.cpp's string helpers. Names are guesses.

#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

// A bounded sprintf: stops the game with a message if the text does not fit in size bytes.
void SafeSprintf(char* buf, int size, const char* fmt, ...);
// A bounded copy that turns spaces into underscores.
void CopyWithUnderscores(char* dst, int size, const char* src);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
// Whether two names are the same, ignoring case. Helper name unproven
inline int SameName(const char* a, const char* b) { return strcasecmp(a, b) == 0; }
#endif

#endif
