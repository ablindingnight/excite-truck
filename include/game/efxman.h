#ifndef GAME_EFXMAN_H
#define GAME_EFXMAN_H
// The world loads and updates car effects through this manager.
// Fire effects use the exhaust frames stored in EfxInfo.

struct RaceSetup;
// Car effect data and the effects manager interface.
#include "game/common.h"

// One car's effect description: its efx.val table and exhaust nodes.
struct EfxInfo {
    EfxInfo(void);
    ~EfxInfo(void);
    void LoadEffectFile(const char* car, s32 model, u32 flags);
    void SetupExhaustEffects(s32 model, u32 flags);
    // The car's efx.val table (0 when the car has none); the effect lookups read it and the destructor frees it.
    ValueTable* node;  // offset 0x0
    // Up to eight exhaust joint matrices in number order. Lookup stops at the first missing joint.
    ValMatrix* ex[8];  // offset 0x4
    // Exhaust joints found (0 to 8); exhaust torches, backfires and exhaust smoke loop over them.
    s32 n;            // offset 0x24
};

void InitEfxSystems(RaceSetup* a);
void ShutdownEfxSystems(void);
void LoadAllEffects(RaceSetup* a);
void FreeAllEfx(void);
void ResetAllEfx(void);
void EfxResetParticleTime(void);
void EfxUpdateParticles(void);
void UpdateAllEfx(void);
void DrawTrackObjectEffects(int mode);
void DrawRaceGroundMarkings(int );
void DrawAllEfx(int mode);
void DrawEfxSystems(int );
s32 GetEfxCarCount(void);
u32 EfxRandomMod(u32 n);
int EfxRandomInt(int lo, int hi);
f32 EfxRandomFloat(f32 lo, f32 hi);
int CheckEffectKeyExists(EfxInfo* model, const char* key);
ValueNode* FindEffectNode(EfxInfo* model, const char* key);
ValVec3 GetEffectNodeVector(const EfxInfo* model, const char* node, const char* key);
ValVec3 GetNodeVector3(const EfxInfo* model, const char* node, const char* key, ValVec3 def);
ValMatrix* GetCarExhaustFrame(EfxInfo* model, int exhaust_index);
EfxInfo* GetEffectInfo(s32 i);
int FindEfxCarJoint(EfxInfo* model, const char* name, ValMatrix** out);

#endif
