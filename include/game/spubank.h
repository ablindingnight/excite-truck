#ifndef GAME_SPUBANK_H
#define GAME_SPUBANK_H
// Race speech requests go to a silent player.
#include "game/common.h"

s32 SpuQueueLoadBank(const char* name);
void UnloadAudioBankQueue(s32);
void SpuPlayBankSpeech(s32 a, s32 b);
void SpuSetBankPauseVolume(int mode, int on);

#endif
