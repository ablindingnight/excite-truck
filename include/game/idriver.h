#ifndef GAME_IDRIVER_H
#define GAME_IDRIVER_H
// A car's driver (aidriver.cpp): the AI driver (aicar), the player's driver and the player controller that runs the
// drivers (playcar), the null and park drivers (aidriver). The defaults are inline.
// This header only declares the slots: springcar, which drives one, has no copy of the defaults. The units that
// derive drivers include idriver_inl.h.
// Each slot takes the widest argument list any caller or override uses.
// Init takes the car descriptor. ApplyPackets takes two packets and an interpolation fraction.
// OnHit receives force and contact position. OnImpulse receives impulse and contact position.
#include "game/common.h"

class CarBody;
struct CarDesc;

// SpringCar's controller interface for setup, connection, updates, collision
// notifications and packet transfer.
class IDriver {
public:
    virtual ~IDriver(void);
    virtual void Init(CarBody* car, CarDesc* desc) = 0;
    virtual void SetCar(CarBody* car);
    virtual u32 Flags(void);
    virtual int GetPacketSize(const u8* packet);
    virtual void ApplyPackets(const u8* a, const u8* b, f32 t, int* size_a, int* size_b);
    virtual int FillPacket(u8* packet);
    virtual void Connect(void) = 0;
    virtual void Stop(void) = 0;
    virtual void Update(void);
    virtual void Reset(void);
    virtual void PostRace(void);
    virtual void OnHit(const RVec3* force, const RVec3* at, int kind, u8* other);
    virtual void OnImpulse(const RVec3* impulse, const RVec3* at, int kind, u8* other);
    virtual void Lap(void);
    virtual void OnPlaced(void);
};

#endif
