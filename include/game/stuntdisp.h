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
    // Adds no cleanup when the HUD event pool or the results list destroys its stunt displays.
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
    // Leaves the display pools to the HUD and results list when those factories are destroyed.
    virtual ~StuntFactory(void) {}
    virtual StuntDisplay* Alloc(void) = 0;
};

// Stunt meter interface shared by Tracker and TrackerArray. BetaCar holds the array as meterObj.
class Meter {
public:
    // Starts the meter base without creating trackers or setting the car's score scale.
    Meter(void) {}
    // Does no further cleanup after a tracker or the array that owns it is destroyed.
    virtual ~Meter(void) {}                       // 0x08
    virtual void Init(void) = 0;                  // 0x0C
    // Leaves the car hit tracker unchanged when the array resets its trackers.
    virtual void Reset(void) {}                   // 0x10
    virtual f32 Rate(const CarBody* rc) = 0;         // 0x14
    virtual void Dump(void) = 0;                  // 0x18
    // Unused activation hook. TrackerArray stores the active flag itself without forwarding it to the trackers.
    virtual void SetActive(u8 on) {}              // 0x1C
    // Ignores the hit magnitude and other car index forwarded by an active array. Only CarHitTracker handles hits.
    virtual void Hit(f32 mag, int other) {}       // 0x20
    // Ignores tree volume hits of type 1003 forwarded by the active array. Only CloseCallTracker handles them.
    virtual void Bump(const CarBody* rc, int kind, void* other) {}  // 0x24
    // Does nothing when the array stops the crash tracker, which has no timed or counted stunt to finish.
    virtual void Stop(const CarBody* rc) {}          // 0x28
    // Discards the value and award kind on trackers with no award handler, even when the meter is active.
    virtual void Award(f32 v, CarBody* rc, int kind) {}  // 0x2C
    // Unused base hook. Eight trackers inherit Tracker's empty Start. DriftTracker tests sliding if it has sound.
    virtual void Start(const CarBody* rc) {}         // 0x30
    // Run on each tree hit (BetaMaster::b2Body, surface 's'), not a landing; only CloseCallTracker acts on it.
    virtual void Land(const CarBody* rc) {}          // 0x34
    // Unused zero result. TrackerArray tests its children's totals for any nonzero value, and Tracker overrides this.
    virtual s32 Total(void) const { return 0; }         // 0x38
    virtual void Crash(const CarBody* rc) = 0;       // 0x3C
    // Leaves the output alone and returns false. The array gets here only if AirTracker reports nothing pending.
    virtual int Pending(f32* out) const { return 0; }   // 0x40
    // Returns false. The array only checks these other trackers when the first one, AirTracker, has no positive rank.
    virtual int AirRanked(void) const { return 0; }     // 0x44
    virtual void Fill(StuntFactory* l) const = 0;          // 0x48
};

#endif
