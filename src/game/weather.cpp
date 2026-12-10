// Weather (0x801E1874-0x801E1F8C): fog, precipitation and lightning settings from the track's
// "weather" table, the lightning flash state machine, and rain/thunder sounds. Names are guesses
// apart from the value keys and sound names.
// Updated in the physics tick (phystask calls UpdateWeatherEffects).
// Talks to: phystask, trkefx, sound, random; precip and sunflare read it.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/sound.h"
#include "game/weather.h"
#include "game/mathutil.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
ValueNode* FindTrackEffectNode(const char* name);  // track effect table lookup
int RandomInt(int id, int range);        // random int
f32 GetRandomFloatInRange(int id, f32 lo, f32 hi);   // random float
}

extern "C" GameSound* CreateSound2D(const char* name, int a);

// Restarts a playing sound, else plays it.
static inline void Retrigger(GameSound* s) {
    if (s->playing) {
        s->Restart();
    } else {
        s->Play();
    }
}

struct WeatherState {
    s32 lightning;   // offset 0x0 (0 off, 1 idle, 2 flash, 3 thunder)
    f32 flash;       // offset 0x4
    f32 target;      // offset 0x8
    f32 thunderAt;   // offset 0xC
    f32 angle;       // offset 0x10
    GameSound* rain;    // offset 0x14
    GameSound* thunder; // offset 0x18
};

struct WeatherPlayer {
    u8 pad0[0xD4];
    f32 flashA;  // offset 0xD4
    f32 flashB;  // offset 0xD8
    f32 angle;   // offset 0xDC
};

struct WeatherRace {
    u8 pad0[4];
    WeatherPlayer players[4];  // offset 0x4 (stride 0xE0)
    u8 pad384[0x394 - 0x384];
    s32 numPlayers;  // offset 0x394
};

extern f32 gPhysicsTime;     // race clock
extern f32 __float_epsilon[];   // FLT_EPSILON

#define NearZero(x) (FAbs(x) <= __float_epsilon[0])

u8 gWeatherLoaded;  // loaded
u8 gForceLightning;  // force a strike
u8 gLightningEnabled;  // lightning enabled
WeatherState gWeatherStateData;
WeatherDef gWeatherSettings;

extern "C" {

void ResetWeatherConditions(void) {
    gWeatherSettings.precip = 0;
    gWeatherSettings.hasFog = 0;
    gWeatherSettings.night = 0;
    gLightningEnabled = 0;
}

void InitializeWeatherSettings(void) {
    ResetWeatherConditions();
    if (FindTrackEffectNode("weather")) {
        ValueNode* w = FindTrackEffectNode("weather");
        ValueNode* fog = w->FindChild("fog");
        const char* p = w->GetString("precip", "none");
        if (!strcasecmp(p, "rain")) {
            gWeatherSettings.precip = 1;
        } else if (!strcasecmp(p, "snow")) {
            gWeatherSettings.precip = 2;
        }
        gLightningEnabled = w->Has("lightning") ? w->GetBoolValue("lightning") : gWeatherSettings.precip == 1;
        gWeatherSettings.night = w->GetBool("is_night", 0);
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


void UpdateWeatherLightning(void) {
    WeatherState* w = &gWeatherStateData;
    f32 now = gPhysicsTime;
    if (!RandomInt(4, 300) || gForceLightning) {
        if (w->lightning == 1 || gForceLightning) {
            if (RandomInt(4, 10) < 6 || gForceLightning) {
                w->lightning = 2;
                w->angle = GetRandomFloatInRange(4, 0.0f, 6.2831855f);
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
            if (!NearZero(w->target)) {
                w->target = 0.0f;
            } else {
                w->lightning = 1;
            }
        }
        w->flash += 0.5f * (w->target - w->flash);
    }
    if (gWeatherStateData.thunder && w->thunderAt > 0.0f && now > w->thunderAt) {
        Retrigger(gWeatherStateData.thunder);
        w->thunderAt = -1.0f;
    }
}

void ClearWeatherLoaded(void) { gWeatherLoaded = 0; }

void InvalidateWeatherSettings(void) { gWeatherLoaded = 0; }

WeatherDef* GetWeatherDef(void);

void InitializeWeatherSounds(void) {
    if (GetWeatherDef()->precip == 1) {
        gWeatherStateData.rain = CreateSound2D("rain.sfx", 2);
        gWeatherStateData.thunder = CreateSound2D("thunder.sfx", 2);
    }
}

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

void ResetLightning(void) {
    gWeatherStateData.lightning = gLightningEnabled != 0;
    gWeatherStateData.flash = 0.0f;
    gWeatherStateData.target = 0.0f;
    gWeatherStateData.thunderAt = -1.0f;
}

void UpdateWeatherEffects(void) {
    if (gWeatherStateData.rain) {
        gWeatherStateData.rain->PlayLoop();
    }
    if (gWeatherStateData.lightning) {
        UpdateWeatherLightning();
    }
}

void SetPlayerLightning(WeatherRace* r) {
    for (int i = 0; i < r->numPlayers; i++) {
        WeatherPlayer* p = &r->players[i];
        switch (gWeatherStateData.lightning) {
        case 2:
            p->flashA = 0.25f * gWeatherStateData.flash;
            p->flashB = 0.1f * gWeatherStateData.flash;
            p->angle = gWeatherStateData.angle;
            break;
        case 3:
            p->flashA = 0.0f;
            p->flashB = 0.15f * gWeatherStateData.flash;
            p->angle = 0.0f;
            break;
        default:
            p->flashA = 0.0f;
            p->flashB = 0.0f;
            p->angle = 0.0f;
            break;
        }
    }
}

WeatherDef* GetWeatherDef(void) {
    if (!gWeatherLoaded) {
        InitializeWeatherSettings();
    }
    return &gWeatherSettings;
}

void ForceLightning(void) { gForceLightning = 1; }

}  // extern "C"
