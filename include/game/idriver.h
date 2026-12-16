#ifndef GAME_IDRIVER_H
#define GAME_IDRIVER_H
// A car's driver (aidriver.cpp): the AI driver (aicar), the player's driver and the player controller that runs the
// drivers (playcar), the null and park drivers (aidriver). The defaults are inline, emitted weak in aidriver.
// This header only declares the slots: springcar, which drives one, has no copy of the defaults (retail has no SetCar
// string there). The units that derive drivers include idriver_inl.h.
// Each slot takes the widest argument list any caller or override uses (the controller passes Init the
// car descriptor and vf1C a time; AIDriver's vf38/vf3C take the hit vectors). Names unproven.
#include "game/common.h"

struct RVec3;
class CarBody;
struct BodyDesc;

class IDriver {
public:
    virtual ~IDriver(void);
    virtual void Init(CarBody* car, BodyDesc* desc) = 0;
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
    virtual void OnHit(const RVec3* dir, const RVec3* b, int kind, u8* other);
    virtual void OnImpulse(const RVec3* pt, const RVec3* imp, int a, u8* other);
    virtual void vf40(void);
    virtual void OnPlaced(void);
};

#endif
