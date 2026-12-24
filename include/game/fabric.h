#ifndef GAME_FABRIC_H
#define GAME_FABRIC_H
// Fabric meshes (fabric.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void InitFabricManagers(void);
void FreeFabricManagers(void);
void UpdateManualFabric(void);
void DrawManualFabric(void);
void AddManualFabric(const char* table, const ValMatrix* frame);
}

#endif
