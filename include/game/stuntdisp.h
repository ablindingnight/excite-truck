#ifndef GAME_STUNTDISP_H
#define GAME_STUNTDISP_H
// A stunt pop-up / results line (StuntDisplay) and what hands them out (StuntFactory: the HUD, the results
// list). betarace implements both; stunts' trackers fill them.
#include "game/common.h"
#include "game/carbody.h"

// StuntEvent and StuntLine accept text and points. StuntLine ignores progress,
// type, stop and readiness calls.
class StuntDisplay {
public:
    virtual ~StuntDisplay(void) {}
    virtual void Text0(const char* fmt, ...) = 0;
    virtual void Text1(const char* fmt, ...) = 0;
    virtual void Text2(const char* fmt, ...) = 0;
    virtual void SetValue(f32 v) = 0;
    virtual void SetPoints(s32 p) = 0;
    virtual void SetType(s32 t) = 0;
    virtual void Stop(void) = 0;
    virtual void SetReady(u8 r) = 0;
};

class StuntFactory {
public:
    virtual ~StuntFactory(void) {}
    virtual StuntDisplay* Alloc(void) = 0;
};

// Stunt meter interface shared by Tracker and TrackerArray. BetaCar holds the array as meterObj.
class Meter {
public:
    Meter(void) {}
    virtual ~Meter(void) {}                       // 0x08
    virtual void Init(void) = 0;                  // 0x0C
    virtual void Reset(void) {}                   // 0x10
    virtual f32 Rate(const CarBody* rc) = 0;         // 0x14
    virtual void Dump(void) = 0;                  // 0x18
    virtual void SetActive(u8 on) {}              // 0x1C
    virtual void Hit(f32 mag, int other) {}       // 0x20
    virtual void Bump(const CarBody* rc, int kind, void* other) {}  // 0x24
    virtual void Stop(const CarBody* rc) {}          // 0x28
    virtual void Award(f32 v, CarBody* rc, int kind) {}  // 0x2C
    virtual void Start(const CarBody* rc) {}         // 0x30
    virtual void Land(const CarBody* rc) {}          // 0x34
    virtual s32 Total(void) const { return 0; }         // 0x38
    virtual void Crash(const CarBody* rc) = 0;       // 0x3C
    virtual int Pending(f32* out) const { return 0; }   // 0x40
    virtual int AirRanked(void) const { return 0; }     // 0x44
    virtual void Fill(StuntFactory* l) const = 0;          // 0x48
};

#endif
