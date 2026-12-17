#ifndef GAME_WEATHER_H
#define GAME_WEATHER_H

struct StatePacket;

#include "game/common.h"

// The race's weather settings (weather.cpp; GetWeatherDef returns the current one). Shared by its readers
// (carlights, sunflare) for the port (one definition).
struct WeatherDef {
    s32 precip;      // offset 0x0 (0 none, 1 rain, 2 snow)
    u8 night;        // offset 0x4
    u32 fogColor;    // offset 0x8
    f32 fogStart;    // offset 0xC
    f32 fogStop;     // offset 0x10
    f32 fogDensity;  // offset 0x14
    u8 hasFog;       // offset 0x18
    int Clear(void) { return night == 0 && precip == 0; }  // dry daylight (sunflare)
};

// weather.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

WeatherDef*GetWeatherDef(void);

void SetPlayerLightning(StatePacket* race);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void ClearWeatherEffects(void);
void ClearWeatherLoaded(void);
void ForceLightning(void);
void InitializeWeatherSounds(void);
void InvalidateWeatherSettings(void);
void ResetLightning(void);
void UpdateWeatherEffects(void);
#ifdef __cplusplus
}
#endif

#endif
