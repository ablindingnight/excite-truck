#ifndef GAME_NETCAR_H
#define GAME_NETCAR_H
// A network-driven car (netcar.cpp; phystask.cpp creates them): it extrapolates and blends toward the
// packets it receives.
#include "game/common.h"
#include "game/carbody.h"

struct Packet;
struct Blend;
class DeityCar;

struct ZVec : ValVec3 {
    ZVec(void);
};

// The name is the game's allocation tag "NetCar" (phystask.cpp).
class NetCar : public CarBody {
public:
    NetCar(void);
    virtual void Init(BodyDesc* desc);
    virtual ~NetCar(void);
    virtual void Reset(void);
    virtual void Update(void);
    void Clear(void);
    int Lost(void) const;
    void Start(void);
    void Extrapolate(Blend* blend);
    void Snap(void);
    void Rotate(Blend* blend);
    void Predict(void);
    void GetBlend(Blend* blend);

    // Three packets. Snap copies slot 0 to slots 1 and 2 and backs their frames up by one and two.
    Packet* ptab;     // offset 0x2700
    // US races create no network cars. Only 0 and 1 are assigned, so state 3 controls are unreachable.
    s32 state;        // offset 0x2704
    // Unused: races make no network cars. Velocity samples that Clear zeroes and Extrapolate and Snap would read.
    ZVec v[3];        // offset 0x2708
    // Clear zeros this acceleration. Packet prediction would use it, but race setup creates no network cars.
    ZVec acc;         // offset 0x272C
    // Blends two packet rotations before advancing by dt. Rotate needs state 3, which this build never sets.
    f32 t;            // offset 0x2738
    // Unused blend step of 1. A network car would advance t after interpolating the two packet rotations.
    f32 dt;           // offset 0x273C
    // Set on link loss. The control path needs this clear and state 3, which this build never sets.
    u8 waiting;       // offset 0x2740
    // This flag or link zero gives full weights. Only the unreached state 3 block clears it; races make no net cars.
    u8 first;         // offset 0x2741
    // Unused identity pose. A lost network car would restore it before clearing both velocities.
    ValMatrix home;        // offset 0x2744
    // Would check mode zero to end a wait and call v24 on loss. Race setup creates no network cars.
    DeityCar* linkObj;    // offset 0x2774
    // No net cars in races. Link changes reset the timer. Only unreachable state 3 tests for 0 to 2 to skip prediction.
    s32 lastLink;     // offset 0x2778
    // Unused in races. Clear and link changes stamp milliseconds for the state-zero timeout in race state 1.
    s32 time;         // offset 0x277C
};

#endif
