#ifndef GAME_SPUBANK_H
#define GAME_SPUBANK_H
// spubank.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
s32 SpuQueueLoadBank(const char* name);
void UnloadAudioBankQueue(s32);
void SpuPlayBankSpeech(s32 a, s32 b);
void SpuSetBankPauseVolume(int mode, int on);
}

#endif
