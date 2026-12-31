#ifndef GAME_WHEELMOD_H
#define GAME_WHEELMOD_H

// Animated wheel model and blur/shadow state (wheelmod.cpp; owned by CarModel).
#include "game/animobj.h"
#include "game/animslot.h"

struct WheelClass;
struct CarDrawWheel;

// Wheel model with its own pose and spin. CarModel manages four of these
// and updates them from the car's wheel draw state.
struct WheelMod {
    WheelMod(const char* name, s32 car_index, s32 i);
    WheelMod(const char* name);
    ~WheelMod(void);
    void PoseFromState(const CarDrawWheel* wheel_state, const ValMatrix* car_frame, f32 scale);
    void DrawSpinning(f32 unused, int lod0);
    void DrawLod0(f32 unused);
    void DrawModel(const ValMatrix* wheel_frame);
    void DrawShadowLod(f32 d2, f32 height);
    void DrawShadow(const ValMatrix* wheel_frame, f32 length);
    void DrawGroundShadow(const ValMatrix* wheel_frame, s16 hint);
    int GetLODFromDistance(const ValVec3* pos);
    void DrawLod(int lod, f32 spin_angle);
    void Register(void);
    void Unregister(void);
    f32 GetTireRadius(void);

    // The shared wheel class (LOD models, shadow, tire radius and scale), found or loaded by name.
    WheelClass* cls;  // offset 0x0
    u32 state;        // offset 0x4: 3 = knocked off the car, so not drawn on it; 0x10 = fast
    // Car index for slot car * 4 + index. The name-only constructor sets car to -1 and starts detached.
    s32 car;          // offset 0x8
    // Wheel corner 0-3 (0 and 2 on the left), -1 for a detached wheel; with car it keys the wheel slot table.
    s32 index;        // offset 0xC
    s32 side;         // offset 0x10: 0 left, 1 right
    u8 detached;      // offset 0x14: not a car's wheel (CarUIModel's preview wheels)
    // The wheel's draw pose: PoseFromState places it from the car frame and the wheel state; identity until then.
    ValMatrix mtx;    // offset 0x18
    // Angle from the wheel state. Both draw helpers pass it unless state is 3. Only rotating LODs turn.
    f32 spin;         // offset 0x48
};

void InitWheelMods(void);
void FreeWheelMods(void);
WheelMod* CreateWheelMod(const char* cls, s32 car, s32 index);
void DeleteWheelMod(WheelMod* w);
void UnloadWheelMod(WheelMod* w);
s32 GetWheelModSize(void);
WheelMod* CreateWheelModIn(const char* cls, void* mem);
WheelMod* GetWheelMod(s32 car, s32 index);

// A loose wheel as the world draws it.
class WheelAnim : public AnimObj {
public:
    WheelAnim(const void* msg);  // msg: the physics message block
    // Passes the current pose matrix to DrawModel when a wheel is bound.
    virtual void Draw(void) {
        if (wheel) {
            wheel->DrawModel(&frame);
        }
    }
    // If a wheel is bound, calls DrawGroundShadow with the current pose and Flags() as the ground hint.
    virtual void DrawShadow(void) {
        if (wheel) {
            wheel->DrawGroundShadow(&frame, Flags());
        }
    }
    // Updates the base animation and copies the wheel pose, keeping a wheel only when the slot is live.
    virtual void Set(const AnimSlot* anim_slot) {
        AnimObj::Set(anim_slot);
        slot = *(const WheelPose*)anim_slot;
        if (slot.live) {
            wheel = GetWheelMod(slot.car, slot.index);
        } else {
            wheel = 0;
        }
    }
    // Each update copies the loose wheel pose. Only a live pose selects a model by car and wheel number.
    WheelPose slot;  // offset 0x3C
    // Points to model 4 * car + wheel while live, else null. Shadows need a matching level and ground below.
    WheelMod* wheel;    // offset 0x80
};

#endif
