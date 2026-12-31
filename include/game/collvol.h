#ifndef GAME_COLLVOL_H
#define GAME_COLLVOL_H
// CollVolume groups collision shapes for moving and static bodies.
// Its default draw state blends the previous and current world transforms.

#include "game/common.h"
#include "game/rmtx.h"
#include "game/lerpmtx.h"

extern f32 gPhysicsTickAlpha;  // phystask.cpp

// The collision volume: a physics object's set of collision shapes
// with its frame, world frame and last frame's world frame. collvol.cpp defines most members; phystask.cpp defines
// Notify. Slot names stay vfNN where no string names them.

class CollShape;
class RigidBody;
// The head of a physics object description (file data): its kind and byte size; the kind-specific data follows
// (RigidDesc in rigid.h, collvol.cpp's box volume).
struct BodyDesc {
    // Four-character phob type ('OBST', 'PCAR' ...); CreatePhobOfType finds the class by it; Init copies it to type.
    s32 kind;  // offset 0x0
    // Byte size of the full description. After reading the common header the stream rewinds and maps this many bytes.
    s32 size;  // offset 0x4
};
struct RPacket;

// A volume's draw state in the frame buffer (CollVolume::FillDrawState writes it); the
// kinds that draw more add to it.
struct PhobPose {
    // Frame to draw: prev blended toward world by the physics tick fraction, or world itself at a fraction near 1.
    ValMatrix mtx;  // offset 0x0
    // First ground hint packed just after the matrix. AnimObj reads the same halfword as flags in a draw slot.
    s16 hint;       // offset 0x30
};

// Physics object tracked in gPhobArray. Holds up to four shape pointers,
// ground hints and the previous and current poses used for drawing.
class CollVolume {
public:
    CollVolume(void);
    virtual void Init(BodyDesc* d);  // 0x08
    virtual ~CollVolume(void);       // 0x0C
    virtual void Reset(void);        // 0x10
    // Leaves the volume unchanged in the physics task's end-of-race pass.
    virtual void PostRace(void) {}   // 0x14
    virtual void vf18(void);         // 0x18
    virtual void Update(void);       // 0x1C (calls Transform)
    virtual void PostUpdate(void);         // 0x20
    virtual void Notify(const RVec3* v, const RVec3* at, int kind, void* c, void* by);  // 0x24 (empty in the base)
    // 0x28: writes the draw state: the pose between the last two physics steps and the surface hint.
    virtual void FillDrawState(u8* buf) {
        PhobPose* draw_state = (PhobPose*)(buf + draw_state_offset);
        InterpolateDrawPose(draw_state->mtx, prev, world, gPhysicsTickAlpha);
        draw_state->hint = hint[0];
    }
    // Returns 20 for any packet. Unused: the slot's only caller, Wheel::ApplyPackets, gets Wheel's own override.
    virtual s32 GetPacketSize(const RPacket* p) { return 0x14; }    // 0x2C packet size
    virtual void ApplyPackets(const RPacket* cur, const RPacket* b, f32 t, s32* cur_size, s32* prev_size);  // 0x30
    virtual s32 FillPacket(RPacket* p);    // 0x34
    // Writes a single zero byte to out. No game code calls this slot.
    virtual void vf38(u8* out) { *out = 0; }      // 0x38
    // 0x3C returns null in CollVolume and this in RigidBody. phystask.cpp uses the result to clear nImp at +0x1E4.
    virtual RigidBody* GetRigidBody(void) { return 0; }
    // Reports a non-rigid volume by default, leaving rigid-body handling to the override in RigidBody.
    virtual int IsRigidBody(void) { return 0; }  // 0x40
    // Reports the volume active even when it has no shapes added.
    virtual int IsActive(void) { return 1; }     // 0x44
    void Transform(void);  // the worker Update calls
    void AddShape(CollShape* shape);
    void Xform(RVec3* out, const RVec3* in);
    void SetStatePacketOffset(s32 packet_offset);
    // World is inline, defined in ball.cpp.
    const s16* Hint(void) { return hint; }
    // Stores the ground hint in the first 16-bit slot and leaves the second hint alone.
    void SetHint(int ground_hint) { hint[0] = ground_hint; }
    const ValMatrix* World(void);
    // Includes all subshapes or none by changing nAdded, independently of the IsActive result.
    void SetActive(int on) { nAdded = on ? nSub : 0; }
    // The first shape, or 0 when none is active.
    CollShape* Shape(void) { return (nAdded > 0) ? sub[0] : 0; }
    // The i-th shape, or 0 when out of range.
    CollShape* Shape(int i) {
        if (i >= 0 && i < nAdded) {
            return sub[i];
        }
        return 0;
    }
    // Stays zero. Packet playback would OR the two car packets' flags, but is never enabled. Packing copies this field.
    s32 packet_flags;             // offset 0x4
    s32 draw_state_offset;             // offset 0x8 (draw-state offset)
    // Starts null and retains the body descriptor without reading it back. Init takes the kind from its argument.
    BodyDesc* desc;     // offset 0xC
    // Starts as the descriptor kind. SwapCarControllers would exchange the tags, but no swap is queued in this build.
    s32 type;           // offset 0x10
    // Owned shapes in insertion order. Shape() returns the first when nAdded is positive.
    CollShape* sub[4];  // offset 0x14
    // Active shape count. SetActive can hide every shape by setting this to zero while keeping nSub.
    s32 nAdded;         // offset 0x24
    // Shapes in sub (AddShape raises it, Init clears it); setting nAdded back to it makes all of them active again.
    s32 nSub;           // offset 0x28
    // Largest radius seen by AddShape. Above 20 the body goes on the big list. Otherwise X and Z select the cell.
    f32 radius;         // offset 0x2C
    // Where world sits from mtx, in mtx's axes: non-zero for cars (modelOffset, from the centre of mass) and debris.
    RVec3 offset;       // offset 0x30
    // The physics pose (for a car, its centre of mass). Transform builds world from it and offset.
    ValMatrix mtx;           // offset 0x3C
    // Ground-query hint: -1 once reset, 0 after a ground query with it; no query reads the value. hint[1]: never used.
    s16 hint[2];        // offset 0x6C
    // The draw pose: mtx moved by offset, rebuilt by Transform, which first saves the old one in prev.
    ValMatrix world;         // offset 0x70
    // Previous world transform for drawing between physics ticks. Reset makes both interpolation endpoints equal.
    ValMatrix prev;          // offset 0xA0
};

// Is the volume a car of any kind (generic, player, AI or network)?
static inline int IsCar(const CollVolume* o) {
    u32 t = o->type;
    return t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR';
}


#endif
