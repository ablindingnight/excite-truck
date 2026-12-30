#ifndef GAME_SOUNDSAMPLE_H
#define GAME_SOUNDSAMPLE_H
// Named audio sample descriptor with playback volume (used by sounddash and voicesnd).
#include "game/common.h"

struct SoundSample {
    // 32-byte sample name matched without regard to case. The sound dash cannot create sounds.txt to save volumes.
    char name[0x20];  // offset 0x0
    f32 volume;       // offset 0x20
};

#endif
