#ifndef GAME_WHEELMOD_H
#define GAME_WHEELMOD_H
#include "game/animobj.h"
#include "game/animslot.h"

struct WheelMod;

class WheelAnim : public AnimObj {
public:
    WheelAnim(const char* name);
    virtual ~WheelAnim(void);
    virtual void Draw(void);
    virtual void DrawShadow(void);
    virtual void Set(const AnimSlot* anim_slot);
    WheelPose slot;  // offset 0x3C
    WheelMod* wheel;    // offset 0x80
};

#endif
