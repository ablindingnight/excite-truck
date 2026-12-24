#ifndef GAME_BASE64_H
#define GAME_BASE64_H
// Base64 decoding (base64.cpp): its function, as it defines it.
#include "game/common.h"

extern "C" {
int DecodeBase64String(void* out, s32 size, const char* in);
}

#endif
