#ifndef GAME_SESSIONSCREEN_H
#define GAME_SESSIONSCREEN_H

#include "game/common.h"

// A list of vehicles to choose from or to show as unlocked. garage.cpp's ChassisList is the only class behind it: the
// career, the challenge map, the roll call and the race menu fill one or pick from it.
class SessionScreen {
public:
    // Leaves chassis storage to the derived list when a vehicle, paint or unlock screen discards it.
    virtual ~SessionScreen(void) {}
    virtual void Add(const char* name, int unlocked, int extreme) = 0;  // 0x0C
    virtual void SetTitle(int i, const char* title) = 0;  // 0x10, the unlock screen's heading for it
    virtual int Count(void) = 0;                      // 0x14
    virtual const char* Name(int i) = 0;              // 0x18
    virtual int Unlocked(int i) = 0;                  // 0x1C
    virtual const char* ExtremeName(int i) = 0;       // 0x20
    virtual int HasExtreme(int i) = 0;                // 0x24
    virtual const char* Title(int i) = 0;             // 0x28
};

void ShowUnlockedCarsBetweenPoints(int lo, int hi, SessionScreen* extra, u32* color);

int SelectVehicleAndColor(s32* vehicle, u32* color, int slot, SessionScreen* screen, int difficulty);
void DisplayCarUnlockScreen(SessionScreen* list, u32* color);
SessionScreen* CreateChassisList(int n);
SessionScreen* FilterAvailableCars(u32 flags);

#endif
