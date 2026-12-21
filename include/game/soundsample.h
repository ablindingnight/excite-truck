#ifndef GAME_SOUNDSAMPLE_H
#define GAME_SOUNDSAMPLE_H
// Named audio sample descriptor with playback volume (used by sounddash and voicesnd). Names unproven.
#include "game/common.h"

struct SoundSample {
    char name[0x20];  // offset 0x0
    f32 volume;       // offset 0x20
};

#endif
