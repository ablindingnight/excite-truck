#ifndef GAME_MUTPHOB_H
#define GAME_MUTPHOB_H

// Dynamic breakable/movable physics obstacle (MutPhob, derived from RigidBody; mutphob.cpp). None is placed in the US
// game: no US solid has an event id above 0 (see mutphob.cpp's top).
#include "game/common.h"
#include "game/rigid.h"
#ifndef __MWERKS__
#include "game/shapes.h"  // shapeBuf's size
#endif

struct PhobConfig;

class StaticCollObject;

// One of 64 reusable rigid bodies. Reset leaves it out of collision and simulation, but FillDrawState still
// supplies an AnimPoint with model -1, so it draws nothing (animobj.cpp).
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
    // In use (has a model). SetActive only turns the collision shape on or off.
    virtual int IsActive(void) { return model != -1; }
    virtual void OnHit(const RVec3* f, const RVec3* at, int surface, void* other);
    void Place(int model_id, int model_mask, const ValMatrix* xf, const RVec3* off, const PhobConfig* config,
               StaticCollObject* source);
    void Park(void);
    void SwingUpright(f32 now);
    void InitializeShape(const PhobConfig* config);
    // Model id copied to the draw state. The value -1 marks an inactive chunk, including one parked below the world.
    s32 model;        // offset 0x1EC
    // Place keeps the supplied model mask for the draw pose. Reset sets both mask and model to -1.
    s32 mask;         // offset 0x1F0
    // SwingUpright compares the current Z axis with this one and holds the object at this position as it swings.
    ValMatrix home;        // offset 0x1F4
    // Physics time at spawn. Used both to select the oldest chunk for reuse and to test maxLife.
    f32 spawnTime;    // offset 0x224
    StaticCollObject* src;  // offset 0x228: the scripted object
    CollVolume* car;  // offset 0x22C: the car that hit a hinged chunk
    // A hinged chunk swings upright, tracks contact with a new car and restores its source collision when parked.
    s32 kind;         // offset 0x230
    // Lifetime in physics seconds before normal parking. A hinge can wait longer. Pool reuse can cut it short.
    f32 maxLife;      // offset 0x234
    // A positive ID would queue an emitter using the other body's velocity and slot. US configs keep the -1 default.
    s32 effect;       // offset 0x238
    // Reset clears this unused tag. Sphere and cube write SPHR, tube and hinged shapes write TUBE.
    u32 shapeType;    // offset 0x23C
    // SwingUpright skips Park if the recorded car is closer than 1 + shapeRadius to the hinged chunk's home position.
    f32 shapeRadius;  // offset 0x240
    // Points into shapeBuf, where Init, Reset and InitializeShape build the sphere, box or tube in place.
    CollShape* shape; // offset 0x244
#ifdef __MWERKS__  // the Wii size: the pointers make the shapes larger on a 64-bit PC
    // A cube's BoxSphereShape (0xC4 bytes) runs 0x70 bytes past this buffer and the object; no shipped chunk is
    // a cube.
    u8 shapeBuf[0x54];  // offset 0x248: one of the three shapes, built in place (a SphereShape exactly)
#else
    u8 shapeBuf[sizeof(BoxSphereShape)];  // one of the three shapes, built in place: the largest
#endif
};

void ClearMutPhobs(void);
void MutPhobEnd(void);
MutPhob* SpawnMutPhob(int model, int mask, const ValMatrix* xf, const RVec3* offset, const PhobConfig* config,
                      StaticCollObject* src);
void LoadPhobConfig(PhobConfig* config, ValueNode* node);
void LoadPhobConfigByName(PhobConfig* config, const char* name);

#endif
