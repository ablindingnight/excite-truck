#ifndef GAME_WHEELMOD_H
#define GAME_WHEELMOD_H
#include "game/animobj.h"
#include "game/animslot.h"

struct WheelClass;

struct WheelMod {
    WheelMod(const char* name, s32 car_index, s32 i);
    WheelMod(const char* name);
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

struct CarDrawWheel;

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

void DrawSpinningWheel(WheelMod* w, f32 unused, int lod0);
void DrawWheelModel(WheelMod* wheel, const ValMatrix* wheel_frame);
void DrawWheelShadowLod(WheelMod* wheel, f32 d2, f32 height);
void DrawWheelShadow(WheelMod* wheel, const ValMatrix* wheel_frame, f32 height);
void PoseWheelFromState(WheelMod* wheel, const CarDrawWheel* state, const ValMatrix* car_frame, f32 scale);
void UpdateWheelSpin(WheelMod* w, f32 unused);

#ifdef __cplusplus
}
#endif

#endif
