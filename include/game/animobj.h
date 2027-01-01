#ifndef GAME_ANIMOBJ_H
#define GAME_ANIMOBJ_H
// World objects registered by world.cpp and physics-packet driven animated objects.
#include "game/common.h"

struct AnimSlot;

// Base interface for world objects managed by world.cpp.
class WObj {
public:
    // Allows deletion through a world object pointer. The base destructor has no cleanup of its own.
    virtual ~WObj(void) {}
    // Leaves the world update hook empty. AnimObj receives its packet in a separate update with an argument.
    virtual void Update(void) {}    // 0xC
    virtual void Draw(void) = 0;    // 0x10
    // Leaves the post-draw pass empty unless a derived object overrides it, as CarModel does.
    virtual void PostDraw(void) {}  // 0x14
};

// An animated object's pose matrix, initialized to identity on construction.
struct AnimFrame : ValMatrix {
    // Sets the frame to identity before AnimObj repeats that step in its constructor body.
    AnimFrame(void) { Identity(); }
    // Assigns the ValMatrix base and returns a reference to this animation frame.
    AnimFrame& operator=(const ValMatrix& m) {
        ValMatrix::operator=(m);
        return *this;
    }
};

// A world object that reads its position, orientation and ground hint from each physics snapshot.
class AnimObj : public WObj {
public:
    AnimObj(void);
    // Leaves resource cleanup to derived objects such as AnimModel, which unloads its model.
    virtual ~AnimObj(void) {}
    virtual void Draw(void) = 0;
    virtual f32 Depth(void);
    virtual void DrawShadow(void);
    virtual void Set(const AnimSlot* s);
    void Bind(const void* msg);
    void Update(u8* data);
    s16 Flags(void);

    // Draw pose: the physics snapshot slot's pose, copied by Set each update (identity until the first).
    AnimFrame frame;  // offset 0x4
    // Byte offset assigned by PhysicsAddMessage. Update adds it to the draw state buffer to find this object's slot.
    s32 offset;       // offset 0x34
    // Starts with the initial animation flags. Set replaces the entire value with the incoming slot hint.
    s16 flags;        // offset 0x38
};

// Loads the obstacle model, sends the setup message to physics and releases the model on removal.
// Unused: drawing the model as a whole would show every part. Track obstacles choose which parts to show.
class AnimModel : public AnimObj {
public:
    AnimModel(const void* msg, const char* model);  // msg: the physics message block
    virtual ~AnimModel(void);
    virtual void Draw(void);

    s32 model;        // offset 0x3C: model instance
};

#endif
