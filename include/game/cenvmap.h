#ifndef GAME_CENVMAP_H
#define GAME_CENVMAP_H
// Loads reflection maps and captures changing scene reflections.
#include "game/common.h"

extern "C" {
void LoadEnvironmentMaps(int mode);
void FreeEnvMaps(void);
void UpdateEnvMaps(const ValMatrix* cam, const ValVec3* position, int objects);
void OnEnvMapAfterTrackDraw(void);
void EndEnvironmentMapCapture(void);
void DrawEnvMapDebug(void);
void SetAutogenEnvMap(const char* unused);
}

#endif
