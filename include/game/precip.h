#ifndef GAME_PRECIP_H
#define GAME_PRECIP_H
// precip.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void InitializeWeatherEffects(void);
void ShutdownPrecip(void);
void ResetRainEffects(void);
void UpdatePrecip(void);
void DrawLightning(void);
void ApplyWeatherFog(void);
void DrawWeatherEffects(void);
void DisableFog(void);
}

#endif
