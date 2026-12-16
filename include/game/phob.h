#ifndef GAME_PHOB_H
#define GAME_PHOB_H

#include "game/common.h"

struct PhobMsg;
struct RPacket;
class RigidBody;

// A physics object (phystask.cpp): pose matrices plus the virtual interface the physics loop drives. ringchal's
// teleport check takes one (retail CheckTeleport__...ObjSetFP4Phob) and reads its position, mtx.pos. Slot and
// field names are unproven unless noted.
class Phob {
public:
    virtual void Init(PhobMsg* m);       // 0x8
    virtual ~Phob(void);                 // 0xC
    virtual void Reset(void);            // 0x10
    virtual void PostRace(void);             // 0x14
    virtual void vf18(void);             // 0x18
    virtual void Update(void);           // 0x1C
    virtual void PostUpdate(void);             // 0x20
    virtual void vf24(void);             // 0x24
    virtual void FillDrawState(u8* buf);          // 0x28
    virtual s32 GetPacketSize(const RPacket* p);        // 0x2C
    virtual void ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* size_a, s32* size_b);  // 0x30
    virtual void FillPacket(void);             // 0x34
    virtual void vf38(void);             // 0x38
    virtual RigidBody* GetRigidBody(void);         // 0x3C
    virtual int IsRigidBody(void);              // 0x40
    virtual int IsActive(void);              // 0x44
    s32 packet_flags;               // offset 0x4
    s32 draw_state_offset;               // offset 0x8
    u8 padC[0x3C - 0xC];
    ValMatrix mtx;   // offset 0x3C
    s16 hint[2];          // offset 0x6C
    ValMatrix world; // offset 0x70
    ValMatrix prev;  // offset 0xA0
};

#endif
