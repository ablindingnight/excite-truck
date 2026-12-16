#ifndef GAME_EFXMAN_H
#define GAME_EFXMAN_H
// efxman.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
// One car's effect description: its efx.val table and exhaust nodes.
struct EfxInfo {
    EfxInfo(void);
    ~EfxInfo(void);
    ValueTable* node;  // offset 0x0
    ValMatrix* ex[8];  // offset 0x4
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

#ifdef __cplusplus
extern "C" {
#endif

void DrawRaceGroundMarkings(int unused);
void DrawTrackObjectEffects(int mode);
int EfxRandomInt(int lo, int hi);
void DrawAllEfx(int mode);
void DrawEfxSystems(int unused);
void EfxResetParticleTime(void);
void EfxUpdateParticles(void);
void FreeAllEfx(void);
#ifdef __cplusplus
}
#endif

#endif
