#ifndef GAME_DIFFICULTY_H
#define GAME_DIFFICULTY_H
// difficulty.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
int GetDifficultyLevelIndex(const char* name);
void InitializeDifficulty(void);
int GetDifficultyLevel(void);
f32 GetDifficultyFloat(const char* key);
const char*GetDifficultyTuningString(const char* key);
int GetDifficultyTuningBool(const char* key);
void FreeDifficulty(void);
const char*GetDifficultyString(const char* key, int level, int event);
bool GetDifficultyBool(const char* key, int level, int event);
}

#endif
