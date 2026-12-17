#ifndef GAME_EFXMAN_H
#define GAME_EFXMAN_H

struct RaceSetup;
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


void DrawRaceGroundMarkings(int );
void DrawTrackObjectEffects(int mode);
int EfxRandomInt(int lo, int hi);
void DrawAllEfx(int mode);
void DrawEfxSystems(int );
void EfxResetParticleTime(void);
void EfxUpdateParticles(void);
void FreeAllEfx(void);
int CheckEffectKeyExists(EfxInfo* model, const char* key);
ValueNode* FindEffectNode(EfxInfo* model, const char* key);
EfxInfo* GetEffectInfo(s32 i);
ValMatrix* GetCarExhaustFrame(EfxInfo* model, int exhaust_index);
ValVec3 GetEffectNodeVector(const EfxInfo* model, const char* node, const char* key);
void InitEfxSystems(RaceSetup* a);
void LoadAllEffects(RaceSetup* a);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
ValVec3 GetNodeVector3(const EfxInfo* model, const char* node, const char* key, ValVec3 def);
void ResetAllEfx(void);
void ShutdownEfxSystems(void);
void UpdateAllEfx(void);
#ifdef __cplusplus
}
#endif

#endif
