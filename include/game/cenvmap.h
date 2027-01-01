#ifndef GAME_CENVMAP_H
#define GAME_CENVMAP_H
// Truck reflections. Update binds the sky, reflection and ambient textures on separate paths.
#include "game/common.h"

void LoadEnvironmentMaps(int mode);
void FreeEnvMaps(void);
void UpdateEnvMaps(const ValMatrix* cam, const ValVec3* position, int objects);
void OnEnvMapAfterTrackDraw(void);
void EndEnvironmentMapCapture(void);
void DrawEnvMapDebug(void);
void SetAutogenEnvMap(const char* unused);

#endif
