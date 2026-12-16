#ifndef GAME_DIFFICULTY_H
#define GAME_DIFFICULTY_H
// difficulty.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int GetDifficultyLevel(void);
const char*GetDifficultyTuningString(const char* key);
f32 GetDifficultyFloat(const char* key);
int GetDifficultyLevelIndex(const char* name);
const char*GetDifficultyString(const char* key, int level, int event);

void FreeDifficulty(void);
int GetDifficultyBool(const char* key, int level, int event);
int GetDifficultyTuningBool(const char* key);
void InitializeDifficulty(void);

#ifdef __cplusplus
}
#endif

#endif
