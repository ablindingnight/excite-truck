#ifndef GAME_ANIMPOINT_H
#define GAME_ANIMPOINT_H
// Physics-driven sprite point object (defined in animobj.cpp).
#include "game/animobj.h"

// Sprite-point render state copied from the physics state packet.
#include "game/animslot.h"
// AnimPoint's sprite, size and color. Draw skips sprite -1 and passes size as the model element mask.
struct PointSlot : AnimSlot {
    // Model handle, or -1 to skip drawing. DrawModelMasked takes the size field as its element mask.
    s32 sprite;     // offset 0x34
    // A shed panel supplies its part bit. Unused sign debris would supply a model mask. Model -1 skips drawing.
    s32 size;       // offset 0x38
    // Panel body color or zero for mutable debris. Zero draws without a color command, and sprite -1 skips drawing.
    u32 color;      // offset 0x3C
};

// World object that draws a textured sprite at a physics-driven pose (animobj.cpp).
class AnimPoint : public AnimObj {
public:
    AnimPoint(const void* msg);
    virtual ~AnimPoint(void);
    virtual void Draw(void);
    virtual void Set(const AnimSlot* s);

    // The draw slot Set copies whole each update (pose, hint, model, mask, color); sprite -1 until the first.
    PointSlot point;  // offset 0x3C
};

#endif
