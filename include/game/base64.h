#ifndef GAME_BASE64_H
#define GAME_BASE64_H
// Reads up to the requested number of bytes from the game's Base64 text.
#include "game/common.h"

int DecodeBase64String(void* out, s32 size, const char* in);

#endif
