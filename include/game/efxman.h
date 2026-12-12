#ifndef GAME_EFXMAN_H
#define GAME_EFXMAN_H
// efxman.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
class EfxTable;

// One car's effect description: its efx.val table and exhaust nodes.
struct EfxInfo {
    EfxInfo(void);
    ~EfxInfo(void);
    EfxTable* node;   // offset 0x0
    void* ex[8];      // offset 0x4
    s32 n;            // offset 0x24
};

extern "C" {
#endif

f32 EfxRandomFloat(f32 lo, f32 hi);
s32 GetEfxCarCount(void);
u32 EfxRandomMod(u32 n);

#ifdef __cplusplus
}
#endif

#endif
