#ifndef GAME_ANIMPOINT_H
#define GAME_ANIMPOINT_H
// Physics-driven sprite point object (defined in animobj.cpp). Names are guesses.
#include "game/animobj.h"

// Sprite-point render state copied from the physics state packet.
struct PointSlot {
    ValMatrix frame;    // offset 0x0
    s16 flags;      // offset 0x30
    s32 sprite;     // offset 0x34
    s32 size;       // offset 0x38
    u32 color;      // offset 0x3C
};

// World object that draws a textured sprite at a physics-driven pose (animobj.cpp).
class AnimPoint : public AnimObj {
public:
    AnimPoint(const void* msg);
    virtual ~AnimPoint(void);
    virtual void Draw(void);
    virtual void Set(const AnimSlot* s);

    PointSlot point;  // offset 0x3C
};

#endif
