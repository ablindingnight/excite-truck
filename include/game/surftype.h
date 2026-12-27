#ifndef GAME_SURFTYPE_H
#define GAME_SURFTYPE_H
// A ground surface type (surftype.cpp's table, GetSurfType): grip, slip and drag, its sound and effect. carbody
// reads the first four fields.
#include "game/common.h"

// One of eight surface entries with grip, slip, drag, sound and effect settings. GetSurfType falls back to entry zero.
struct SurfType {
    f32 grip;       // offset 0x0
    f32 slip;       // offset 0x4
    f32 drag;       // offset 0x8
    s8 sound;       // offset 0xC
    u8 effect;      // offset 0xD
    s32 soundType;  // offset 0x10
};

// surftype.cpp's functions, as it defines them.

void LoadSurfaceTypes(void);
void ResetSurfaceTypes(void);
SurfType* GetSurfType(int i);
s32 GetSurfaceTypeId(const char* name);

#endif
