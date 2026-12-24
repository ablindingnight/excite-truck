#ifndef GAME_DRIVMOD_H
#define GAME_DRIVMOD_H
// Driver model (drivmod.cpp): its functions, as it defines them.
#include "game/common.h"

struct DriverModel;
struct CarDrawState;

extern "C" {
void DriverModelBegin(void);
void DriverModelEnd(void);
DriverModel* CreateDriverModel(const char* name, int skel, int inst);
void FreeDriverModel(DriverModel* p);
void DrawDriverModel(DriverModel* d, const CarDrawState* car, int show);
}

#endif
