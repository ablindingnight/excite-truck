#ifndef GAME_STRMBANK_H
#define GAME_STRMBANK_H
// strmbank.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitStreamBanks(void);
void FreeStreamBankManager(void);
int LoadStreamBank(const char* name);
void UnloadAudioBank(s32 bank);
void StrmPlayBankSample(s32 a, s32 b, s32 c);
}

#endif
