#ifndef GAME_ANIMOBJ_H
#define GAME_ANIMOBJ_H
// World objects registered by world.cpp and physics-packet driven animated objects.
#include "game/common.h"

struct AnimSlot;

// Retail has no WObj table of its own: every unit that includes this emits weak Update/PostDraw copies and the linker
// drops them (world.cpp, animobj.cpp, trackobj.cpp).
class WObj {
public:
    virtual ~WObj(void) {}
    virtual void Update(void) {}    // 0xC
    virtual void Draw(void) = 0;    // 0x10
    virtual void PostDraw(void) {}  // 0x14
};

// An animated object's frame: a pose that starts as the identity. Retail writes the identity twice (rot.x.x is
// stored before and again after), so the member has a constructor of its own. Name unproven.
struct AnimFrame : ValMatrix {
    AnimFrame(void) { Identity(); }
    AnimFrame& operator=(const ValMatrix& m) {
        ValMatrix::operator=(m);
        return *this;
    }
};

class AnimObj : public WObj {
public:
    AnimObj(void);
    virtual ~AnimObj(void) {}
    virtual void Draw(void) = 0;
    virtual f32 Depth(void);
    virtual void DrawShadow(void);
    virtual void Set(const AnimSlot* s);
    void Bind(const char* name);
    void Update(u8* data);
    s16 Flags(void);

    AnimFrame frame;  // offset 0x4
    s32 offset;       // offset 0x34
    s16 flags;        // offset 0x38
};

class AnimModel : public AnimObj {
public:
    AnimModel(const char* msg, const char* model);  // msg: the physics message block
    virtual ~AnimModel(void);
    virtual void Draw(void);

    s32 model;        // offset 0x3C: model instance
};

#endif
