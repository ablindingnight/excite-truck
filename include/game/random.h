#ifndef GAME_RANDOM_H
#define GAME_RANDOM_H
// random.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void ResetAllRandomGenerators(void);
void RandomEnd(void);
void ResetRandomGenerator(int index);
void SeedRandomGenerator(int index, int ij, int kl);
int RandomInt(int index, int n);
int RandomIntInRange(int index, int lo, int hi);
f32 GetRandomFloatInRange(int index, f32 lo, f32 hi);
}

#endif
