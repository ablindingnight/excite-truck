#ifndef GAME_VOICESND_H
#define GAME_VOICESND_H
// voicesnd.cpp's functions that other files use, as it defines them.
#include "game/common.h"

struct SoundSample;

extern "C" {
void CreateVoiceSoundMixer(void);
s32 GetSoundSampleCount(void);
SoundSample* GetSoundSample(int i);
}

#endif
