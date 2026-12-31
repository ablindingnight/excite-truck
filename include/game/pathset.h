#ifndef GAME_PATHSET_H
#define GAME_PATHSET_H
// PathSet supplies a centre line and a racing line for each car.
// RacingLines passes only the car index to the racing line source on a switch.

#include "game/common.h"

struct IdealLineRes;

// AI centre-line and racing-line provider interface (implemented by ilresmgr; used by deity and orbit).
// Note: the virtual destructor sits in the final slot.
class PathSet {
public:
    virtual IdealLineRes* GetLine(int i) = 0;              // 0x08 centre line
    virtual IdealLineRes* GetRacingLine(int i) = 0;        // 0x0C
    virtual IdealLineRes* CenterFor(int car) = 0;          // 0x10
    virtual IdealLineRes* LineFor(int car) = 0;            // 0x14
    virtual void Snap(int car, const f32* pos) = 0;        // 0x18
    // 0x1C: moves `car` to another racing line. orbit passes a second flag (crazy driving on/off) that
    // RacingLines ignores.
    virtual void Switch(int car, int on) = 0;
    // Unused base reset. RacingLines overrides it to reset the center source before the racing source.
    virtual void Reset(void) {}                            // 0x20
    virtual void Assign(void) = 0;                         // 0x24
    // Does no further cleanup after RacingLines deletes both line sources.
    virtual ~PathSet(void) {}                              // 0x28
};

PathSet* GetRacingLines(void);

#endif
