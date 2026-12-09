#ifndef GAME_IDRIVER_H
#define GAME_IDRIVER_H
// A car's driver (aidriver.cpp): the AI driver (aicar), the player's driver and the player controller that runs the
// drivers (playcar), the null and park drivers (aidriver). The defaults are inline, emitted weak in aidriver.
// Each slot takes the widest argument list any caller or override uses (the controller passes Init a second
// pointer and vf1C a time; AIDriver's vf38/vf3C take the hit vectors). Names unproven.
#include "game/common.h"

struct RVec3;

extern "C" void GamePanic(const char* fmt, ...);  // fatal

class IDriver {
public:
    virtual ~IDriver(void) {}
    virtual void Init(void* car, void* q) = 0;
    virtual void SetCar(void* car) { GamePanic("idriver: SetCar not overridden"); }
    virtual u32 Flags(void) { return 0; }
    virtual int GetPacketSize(int x) { return 0; }
    virtual void ApplyPackets(int a, int b, int* c, int* d, f32 t) {
        *d = 0;
        *c = 0;
    }
    virtual int FillPacket(int x) { return 0; }
    virtual void Connect(void) = 0;
    virtual void Stop(void) = 0;
    virtual void Update(void) {}
    virtual void Reset(void) {}
    virtual void PostRace(void) {}
    virtual void OnHit(const RVec3* dir, RVec3* b, int kind, u8* other) {}
    virtual void OnImpulse(const RVec3* pt, RVec3* imp, int a, u8* other) {}
    virtual void vf40(void) {}
    virtual void OnPlaced(void) {}
};

#endif
