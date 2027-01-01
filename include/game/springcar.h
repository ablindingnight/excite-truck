#ifndef GAME_SPRINGCAR_H
#define GAME_SPRINGCAR_H
// Each player or computer truck has eight spring-wall slots (surface 0x3EA). See springcar.cpp for
// the rebound and lost-truck checks. Lift resets run, but the lift itself is disabled.

#include "game/common.h"
#include "game/carbody.h"
#include "game/collshape.h"

// Player/AI-driven CarBody subclass steered by an IDriver with track spring walls and lift
// (springcar.cpp).

class SpringCar;
class IDriver;  // idriver.h

// SpringCar lift state, count, time and vertical force. PostStep checks both lifting and gSpringCarLiftEnabled.
struct Lift {
    // Returns the lift to state 1 and zeros its count, time and vertical force.
    void Reset(void) {
        state = 1;
        count = 0;
        t = 0.0f;
        f = 0.0f;
    }
    void Apply(SpringCar* car);
    void Step(SpringCar* car, f32 rate);

    // Reset writes 1. Unused: the five-step test that would clear it (lifting stays off).
    s32 state;  // offset 0x0
    // Reset writes zero. Unused: the push, weight times clamp(1 - speed / line speed, 0, 1).
    f32 f;      // offset 0x4
    // Reset writes zero. Unused: the start time for the lift's one-second test.
    f32 t;      // offset 0x8
    // Reset clears this unused counter. With lift disabled on every car, it never reaches the fifth qualifying step.
    s32 count;  // offset 0xC
};

// One of eight SpringCar wall slots. Keeps the owning shape, normal, distance and speed ramp.
// A repeat hit on the same owner resets the time.
struct SpringWall {
public:
    int Ramping(void);
    void Apply(SpringCar* car, RVec3* acc);
    // Tests for a vacant wall slot by checking the owner pointer, independent of the ramp timer.
    bool Free(void) const { return owner == 0; }
    void Set(CollShape* w, SpringCar* car, const RVec3* other);

    // A free wall takes the shape frame's X axis and flips it if it points against the other wall's normal.
    RVec3 n;           // offset 0x0
    // Signed velocity along the wall normal at first contact. Drives a 0.2 s ramp toward a clamped rebound target.
    f32 entrySpeed;    // offset 0xC
    // Normal speed target after a 0.2 second ramp. One fifth of the clamped approach speed gives 0.4 to 8 mph.
    f32 targetSpeed;  // offset 0x10
    // Distance one step before contact. Its absolute value is discarded. The force uses a separate predicted distance.
    f32 dist;         // offset 0x14
    // Elapsed time since the wall was claimed or set again by the same shape. Drives the ramp and the release delay.
    f32 time;         // offset 0x18
    // Blends entry to target speed over 0.2 seconds. Contact with the same wall resets the timer.
    f32 ramp;         // offset 0x1C
    // The wall shape that claimed the slot (0: free); Apply frees it 0.2 s after the ramp ends.
    CollShape* owner;   // offset 0x20
};

// CarBody used for AI and local player cars. Keeps the driver, lift state
// and eight wall records alongside the car's physics state.
class SpringCar : public CarBody {
public:
    SpringCar(IDriver* controller);
    virtual void Init(BodyDesc* desc);
    virtual ~SpringCar(void);
    virtual void Reset(void);
    virtual void PostRace(void);
    virtual void FillDrawState(u8* buf);
    virtual s32 GetPacketSize(const RPacket* packet);
    virtual void ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* na, s32* nb);
    virtual s32 FillPacket(RPacket* packet);
    virtual void OnHit(const RVec3* applied_force, const RVec3* contact_point, int kind, void* c);  // 0x48
    virtual void OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* c, void* by);  // 0x4C
    virtual void SetState(const CarPlace* body_state);  // 0x54
    virtual void Lap(void);
    virtual void PostStep(void);  // 0x5C: one frame (the controller's update)
    void SetController(IDriver* controller);
    void CheckLost(void);
    void HitWall(CollShape* w);
    // Clears the owner of every spring wall without changing its other fields.
    void ClearWalls(void) {
        int i;
        for (i = 0; i < sizeof(walls) / sizeof(walls[0]); i++) {
            walls[i].owner = 0;
        }
    }

    // Consecutive missed terrain samples. A good sample, the eleventh miss (respawn) or Reset clears the count.
    // SetState clears the walls but leaves this count alone.
    s32 lost;              // offset 0x2700
    // Unread marker cleared by Init and Reset and set when SetState places the car.
    u8 dead;               // offset 0x2704
    // Cleared after body setup and before the controller connects. No driving or lift code reads this word.
    s32 f2708;             // offset 0x2708
    // The car's controller (a pad or the AI driver), from the constructor or SetController.
    IDriver* ctl;       // offset 0x270C
    // Always zero. Even with the global lift switch on, PostStep never calls Lift::Step.
    u8 lifting;            // offset 0x2710
    // Lift for a car stuck on its rear wheels. Init clears lifting and nothing enables it, so PostStep skips Step.
    Lift lift;             // offset 0x2714
    // HitWall prefers a matching shape, then the last free slot. With neither, all eight slots stay unchanged.
    SpringWall walls[8];   // offset 0x2724
};

#endif
