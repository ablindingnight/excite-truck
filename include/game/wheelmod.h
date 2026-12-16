#ifndef GAME_WHEELMOD_H
#define GAME_WHEELMOD_H
#include "game/animobj.h"
#include "game/animslot.h"

struct WheelClass;

struct WheelMod {
    WheelMod(const char* cls, s32 car, s32 index);
    WheelMod(const char* cls);
    ~WheelMod(void);

    WheelClass* cls;  // offset 0x0
    u32 state;        // offset 0x4: 3 = hidden, 0x10 = fast
    s32 car;          // offset 0x8
    s32 index;        // offset 0xC
    s32 side;         // offset 0x10: 0 left, 1 right
    u8 detached;      // offset 0x14
    ValMatrix mtx;    // offset 0x18
    f32 spin;         // offset 0x48
};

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

#ifdef __cplusplus
extern "C" {
#endif

void InitWheelMods(void);
void FreeWheelMods(void);
f32 GetTireRadius(WheelMod* w);
s32 GetWheelModSize(void);
WheelMod* CreateWheelModIn(const char* cls, void* mem);
WheelMod* CreateWheelMod(const char* cls, s32 car, s32 index);
void DeleteWheelMod(WheelMod* w);
void UnloadWheelMod(WheelMod* w);

#ifdef __cplusplus
}
#endif

#endif
