#ifndef GAME_RANDOM_H
#define GAME_RANDOM_H
// random.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

f32 GetRandomFloatInRange(int index, f32 lo, f32 hi);
int RandomInt(int index, int n);
int RandomIntInRange(int index, int lo, int hi);


void ResetRandomGenerator(int index);
void RandomEnd(void);
void ResetAllRandomGenerators(void);
void SeedRandomGenerator(int index, int ij, int kl);
#ifdef __cplusplus
}
#endif

#endif
