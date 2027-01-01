#ifndef GAME_DRIVMOD_H
#define GAME_DRIVMOD_H
// Driver figure setup, drawing and cleanup. The shipped trucks lack seat and neck joints.
#include "game/common.h"

struct DriverModel;
struct CarDrawState;

void DriverModelBegin(void);
void DriverModelEnd(void);
DriverModel* CreateDriverModel(const char* name, int skel, int inst);
void FreeDriverModel(DriverModel* p);
void DrawDriverModel(DriverModel* d, const CarDrawState* car, int show);

#endif
