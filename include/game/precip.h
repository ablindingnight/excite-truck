#ifndef GAME_PRECIP_H
#define GAME_PRECIP_H
// Set up and draw course fog, lightning and the single-player rain and snow effects.
#include "game/common.h"

void InitializeWeatherEffects(void);
void ShutdownPrecip(void);
void ResetPrecip(void);
void UpdatePrecip(void);
void DrawLightning(void);
void ApplyWeatherFog(void);
void DrawWeatherEffects(void);
void DisableFog(void);

#endif
