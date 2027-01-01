#ifndef GAME_VOICESND_H
#define GAME_VOICESND_H
// Mixer registration and sample volume table access in voicesnd.cpp.
#include "game/common.h"

struct SoundSample;

void CreateVoiceSoundMixer(void);
s32 GetSoundSampleCount(void);
SoundSample* GetSoundSample(int i);

#endif
