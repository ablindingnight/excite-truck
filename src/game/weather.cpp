// Weather: fog, precipitation and lightning settings from the track's
// "weather" table, the lightning flash state machine, and rain/thunder sounds.
// Updated in the physics tick (phystask calls UpdateWeatherEffects).
// Talks to: phystask, trkefx, sound, random.
#include "game/physics.h"
#include <string.h>
#include "game/common.h"
#include "game/random.h"
#include "game/trkefx.h"
#include "game/moduletag.h"
#include "game/sound.h"
#include "game/weather.h"
#include "game/statepacket.h"
#include "game/mathutil.h"

struct WeatherState {
    s32 lightning;   // offset 0x0 (0 off, 1 idle, 2 flash, 3 thunder)
    // Strike brightness: eases half the gap to target per update; SetPlayerLightning scales it per view.
    f32 flash;       // offset 0x4
    // What flash eases to: 1.5 to 3 at a strike, then 0; a roll while flash is above it picks one between flash and 1.
    f32 target;      // offset 0x8
    // Physics time the thunder plays for a state 3 strike (0.5 to 1.5 later); -1 when none is due.
    f32 thunderAt;   // offset 0xC
    // Strike direction, 0 to 2 pi, picked for a state 2 strike; the sky turns the lightning model by it.
    f32 angle;       // offset 0x10
    // rain.sfx, made only when precip is "rain" (the four Rainy tracks); looped every physics update.
    GameSound* rain;    // offset 0x14
    // thunder.sfx, made with the rain; played (or restarted) once thunderAt passes.
    GameSound* thunder; // offset 0x18
};

u8 gWeatherLoaded;  // loaded
u8 gForceLightning;  // force a strike
u8 gLightningEnabled;  // lightning enabled
WeatherState gWeatherStateData;
WeatherDef gWeatherSettings;

// Clears precipitation, fog, night and lightning before the track weather settings are read.
void ResetWeatherConditions(void) {
    gWeatherSettings.precip = 0;
    gWeatherSettings.hasFog = 0;
    gWeatherSettings.night = 0;
    gLightningEnabled = 0;
}

// Reads the track's "weather" node: precip ("rain" is 1, "snow" 2, else 0), lightning (on by default for rain),
// is_night, and an optional "fog" child (color, start, stop, density).
void InitializeWeatherSettings(void) {
    ResetWeatherConditions();
    if (FindTrackEffectNode("weather")) {
        ValueNode* node = FindTrackEffectNode("weather");
        ValueNode* fog = node->FindChild("fog");
        const char* p = node->GetString("precip", "none");
        if (!strcasecmp(p, "rain")) {
            gWeatherSettings.precip = 1;
        } else if (!strcasecmp(p, "snow")) {
            gWeatherSettings.precip = 2;
        }
        gLightningEnabled = node->Has("lightning") ? node->GetBoolValue("lightning") : gWeatherSettings.precip == 1;
        gWeatherSettings.night = node->GetBool("is_night", 0);
        if (fog) {
            const ValVec3& c = fog->GetVec3("color");
            int r = ClampByte(255.0f * c.x);
            int g = ClampByte(255.0f * c.y);
            int b = ClampByte(255.0f * c.z);
            gWeatherSettings.fogColor = ARGB(0xFF, r, g, b);
            gWeatherSettings.fogStart = fog->GetFloat("start");
            gWeatherSettings.fogStop = fog->GetFloat("stop");
            gWeatherSettings.fogDensity = fog->GetFloat("density");
            gWeatherSettings.hasFog = 1;
        }
    }
    gWeatherLoaded = 1;
}

// A roll of 300 that comes up 0 while idle (state 1), or a forced strike in any state, starts a strike: state 2 (a
// flash with a random angle) when RandomInt(4, 10) is under 6 or the strike is forced, else state 3 (a flash with
// thunder due 0.5 to 1.5 later); otherwise, while a flash is above its target, such a roll only picks a new target
// between the flash and 1. The flash eases half the gap a call toward a random target of 1.5 to 3, then back to 0,
// then the state returns to 1. The thunder plays once its time has come.
void UpdateWeatherLightning(void) {
    WeatherState* w = &gWeatherStateData;
    f32 now = gPhysicsTime;
    if (!RandomInt(4, 300) || gForceLightning) {
        if (w->lightning == 1 || gForceLightning) {
            if (RandomInt(4, 10) < 6 || gForceLightning) {
                w->lightning = 2;
                w->angle = GetRandomFloatInRange(4, 0.0f, 2.0f * M_PI);
            } else {
                w->lightning = 3;
                w->thunderAt = now + GetRandomFloatInRange(4, 0.5f, 1.5f);
            }
            w->target = GetRandomFloatInRange(4, 1.5f, 3.0f);
        } else if (w->flash > w->target) {
            w->target = GetRandomFloatInRange(4, w->flash, 1.0f);
        }
    }
    gForceLightning = 0;
    if (w->lightning != 1) {
        if (FAbs(w->flash - w->target) < 0.001f) {
            if (!(FAbs(w->target) <= FLT_EPSILON)) {
                w->target = 0.0f;
            } else {
                w->lightning = 1;
            }
        }
        w->flash += 0.5f * (w->target - w->flash);
    }
    if (gWeatherStateData.thunder && w->thunderAt > 0.0f && now > w->thunderAt) {
        if (gWeatherStateData.thunder->playing) {
            gWeatherStateData.thunder->Restart();
        } else {
            gWeatherStateData.thunder->Play();
        }
        w->thunderAt = -1.0f;
    }
}

// Marks the weather settings not loaded, so GetWeatherDef reads them again; BeginPhysicsInit calls it.
void ClearWeatherLoaded(void) { gWeatherLoaded = 0; }

// Same as ClearWeatherLoaded; ShutdownPhysics calls it.
void InvalidateWeatherSettings(void) { gWeatherLoaded = 0; }

// For rain only: creates rain.sfx and thunder.sfx.
void InitializeWeatherSounds(void) {
    if (GetWeatherDef()->precip == 1) {
        gWeatherStateData.rain = CreateSound2D("rain.sfx", kSndClassEngine2D);
        gWeatherStateData.thunder = CreateSound2D("thunder.sfx", kSndClassEngine2D);
    }
}

// Deletes the thunder sound, then the rain sound, each only if it exists, and clears the pointers.
void ClearWeatherEffects(void) {
    if (gWeatherStateData.thunder) {
        delete gWeatherStateData.thunder;
        gWeatherStateData.thunder = 0;
    }
    if (gWeatherStateData.rain) {
        delete gWeatherStateData.rain;
        gWeatherStateData.rain = 0;
    }
}

// Sets the state to idle (1) when lightning is enabled, else 0, clears the flash and target and cancels the thunder.
void ResetLightning(void) {
    gWeatherStateData.lightning = gLightningEnabled != 0;
    gWeatherStateData.flash = 0.0f;
    gWeatherStateData.target = 0.0f;
    gWeatherStateData.thunderAt = -1.0f;
}

// Loops the rain sound and steps the lightning while it is on.
void UpdateWeatherEffects(void) {
    if (gWeatherStateData.rain) {
        gWeatherStateData.rain->PlayLoop();
    }
    if (gWeatherStateData.lightning) {
        UpdateWeatherLightning();
    }
}

// Copies the lightning into every view: state 2 gives lightning 0.25 * flash, flash 0.1 * flash and the angle; state
// 3 gives flash 0.15 * flash; otherwise all zero.
void SetPlayerLightning(StatePacket* race) {
    for (int i = 0; i < race->numViews; i++) {
        CamView* view = &race->views[i];
        switch (gWeatherStateData.lightning) {
        case 2:
            view->lightning = 0.25f * gWeatherStateData.flash;
            view->flash = 0.1f * gWeatherStateData.flash;
            view->angle = gWeatherStateData.angle;
            break;
        case 3:
            view->lightning = 0.0f;
            view->flash = 0.15f * gWeatherStateData.flash;
            view->angle = 0.0f;
            break;
        default:
            view->lightning = 0.0f;
            view->flash = 0.0f;
            view->angle = 0.0f;
            break;
        }
    }
}

// The weather settings, read again whenever they were marked not loaded.
WeatherDef* GetWeatherDef(void) {
    if (!gWeatherLoaded) {
        InitializeWeatherSettings();
    }
    return &gWeatherSettings;
}

// Sets the forced-strike flag, which the next lightning step uses and clears; Lightning_ASE::OnUpdate calls it.
void ForceLightning(void) { gForceLightning = 1; }
