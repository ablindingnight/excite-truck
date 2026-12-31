#ifndef GAME_WEATHER_H
#define GAME_WEATHER_H
// Declares WeatherDef (fog, night, precipitation) and weather sound/lightning update functions.
// weather.cpp implements these functions.

struct StatePacket;

#include "game/common.h"

// The race's weather settings (weather.cpp; GetWeatherDef returns the current one).
struct WeatherDef {
    s32 precip;      // offset 0x0 (0 none, 1 rain, 2 snow)
    // Night enables car lights even without rain and prevents a clear sky for sun flare. Defaults off.
    u8 night;        // offset 0x4
    // Track fog color packed as ARGB with alpha 0xFF. ApplyWeatherFog passes it to SetFogColor when hasFog is set.
    u32 fogColor;    // offset 0x8
    // Fog begins at this distance, which can be negative. Scotland's rainy track sets it to -100.
    f32 fogStart;    // offset 0xC
    // This is the nominal end. With fog active GX divides the span from the start by the density.
    f32 fogStop;     // offset 0x10
    // Values above 1 shorten the fog range. A magnitude at or below float epsilon disables it.
    f32 fogDensity;  // offset 0x14
    // Set when the fog node supplies the weather settings. Gates fog setup and the later clearing of the GX fog range.
    u8 hasFog;       // offset 0x18
    // Tests for daytime with no precipitation when enabling the sun flare. Fog does not affect the result.
    int Clear(void) { return night == 0 && precip == 0; }  // dry daylight (sunflare)
};

// weather.cpp's functions, as it defines them.

void ClearWeatherLoaded(void);
void InvalidateWeatherSettings(void);
void InitializeWeatherSounds(void);
void ClearWeatherEffects(void);
void ResetLightning(void);
void UpdateWeatherEffects(void);
void SetPlayerLightning(StatePacket* race);
WeatherDef* GetWeatherDef(void);
void ForceLightning(void);

#endif
