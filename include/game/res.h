#ifndef GAME_RES_H
#define GAME_RES_H
// res.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int ResourceExists(const char* name);
void*ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* got);
int ReleaseResource(void* p);
void fn_8012BF24(const char* name);
void LoadResourceSetNow(const char* name);

#ifdef __cplusplus
}
#endif

#endif
