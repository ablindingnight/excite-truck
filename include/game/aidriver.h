#ifndef GAME_AIDRIVER_H
#define GAME_AIDRIVER_H
// aidriver.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

f32 GetAiTunable(const char* key, f32 def);

#ifdef __cplusplus
}
#endif

#endif
