#ifndef GAME_MUTPHOB_H
#define GAME_MUTPHOB_H
#include "game/common.h"
#include "game/rigid.h"

#ifdef __cplusplus
struct PhobConfig;
#endif

struct CollVolume;
struct CollShape;
class StaticCollObject;

class MutPhob : public RigidBody {
public:
    virtual void Init(BodyDesc* d);
    virtual ~MutPhob(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void FillDrawState(u8* buf);
    virtual s32 GetPacketSize(const RPacket* p);
    virtual void ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* na, s32* nb);
    virtual s32 FillPacket(RPacket* p);
    virtual int IsActive(void);
    virtual void OnHit(const RVec3* f, const RVec3* at, int hit_kind, void* c);
    s32 model;        // offset 0x1EC
    s32 mask;         // offset 0x1F0
    ValMatrix home;        // offset 0x1F4
    f32 time;         // offset 0x224
    StaticCollObject* src;  // offset 0x228: the scripted object
    CollVolume* car;  // offset 0x22C: the car that hit a hinged chunk
    s32 kind;         // offset 0x230
    f32 maxLife;      // offset 0x234
    s32 effect;       // offset 0x238
    u32 shapeType;    // offset 0x23C
    f32 shapeRadius;  // offset 0x240
    CollShape* shape; // offset 0x244
    u8 shapeBuf[0x54];  // offset 0x248
};


#ifdef __cplusplus
extern "C" {
#endif
void ClearMutPhobs(void);
void LoadPhobConfig(PhobConfig* config, ValueNode* node);
void LoadPhobConfigByName(PhobConfig* config, const char* name);
void MutPhobEnd(void);
MutPhob* SpawnMutPhob(int model, int mask, const ValMatrix* xf, const RVec3* offset, const PhobConfig* config, StaticCollObject* src);
#ifdef __cplusplus
}
#endif

#endif
