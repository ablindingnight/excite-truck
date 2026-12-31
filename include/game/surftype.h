#ifndef GAME_SURFTYPE_H
#define GAME_SURFTYPE_H
// A ground surface type (surftype.cpp's table, GetSurfType): grip, slip and drag, its sound and effect. carbody
// reads the first four fields.
#include "game/common.h"

// One of eight surface entries with grip, slip, drag, sound and effect settings. GetSurfType falls back to entry zero.
struct SurfType {
    // Surface multiplier for the first two tire force coefficients. Spinout scales it before use.
    f32 grip;       // offset 0x0
    // Surface multiplier for the last two tire force coefficients, combined with spinGrip and airK.
    f32 slip;       // offset 0x4
    // Opposes velocity with at least three wheels down, except below 20 mph within half a second of a hit.
    f32 drag;       // offset 0x8
    // Copied to the wheel on contact. US surface tables leave this at its built-in value. Road audio uses soundType.
    s8 sound;       // offset 0xC
    // Surface overrides preserve the table value of zero. No effect code reads this setting.
    u8 effect;      // offset 0xD
    // Road audio uses the surface index unless remapped. Some tracks give surface 2 the sound of surface 6.
    s32 soundType;  // offset 0x10
};

// surftype.cpp's functions, as it defines them.

void LoadSurfaceTypes(void);
void ResetSurfaceTypes(void);
SurfType* GetSurfType(int i);
s32 GetSurfaceTypeId(const char* name);

#endif
