// Engine sounds (0x80209448-0x80209D4C): a car's engine samples from its engine sound file, each
// faded in and out by rpm and throttle windows and pitched by rpm, louder for the local player's
// car, and all faded out while loading or after the race. Names are guesses apart from the keys and
// messages.
// The fade runs as the "engsnd" background task. Talks to: sound, bg, loading.
#include <string.h>
#include "game/common.h"
#include "game/league.h"
#include "game/cammgr.h"
#include "game/phystask.h"
#include "game/loading.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/sound.h"
#include "game/mathutil.h"

extern "C" {
void RegisterBackgroundTask(void (*fn)(void), const char* name);
void RemoveBackgroundFunction(void (*fn)(void));
int IsArenaOver(void);   // race over
}

void* operator new(size_t size, const char* tag);

extern "C" {
GameSound* Create3DSound(const char* name, int cls, void* vel, void* pos);
Sound2D* CreateSound2D(const char* name, int cls);
}


// The car resource the car holds at 0x26C: carmodel.cpp's CarRes (its value table at 0x2134); was named
// CarSetup here, the 0x138 setup record of carsetup/caruimod/masslist.
#include "game/carres.h"
#include "game/cartypes.h"

struct Car {
    u8 pad0[0x60];
    u8 pos[0xB8];       // offset 0x60
    u8 vel[0xD4];       // offset 0x118
    s32 player;         // offset 0x1EC
    s32 kind;           // offset 0x1F0
    u8 pad1F4[0x6C];
    u8 flags;           // offset 0x260
    u8 pad261[0xB];
    CarRes* setup;    // offset 0x26C
    u8 pad270[0x2360];
    f32 rpm;            // offset 0x25D0
    u8 pad25D4[0x28];
    f32 throttle;       // offset 0x25FC
};

// A fade window: full between lo and hi, fading out over 1/invLo below and 1/invHi above.
struct FadeWindow {
    f32 lo;     // offset 0x0
    f32 hi;     // offset 0x4
    f32 invLo;  // offset 0x8
    f32 invHi;  // offset 0xC
    f32 gain;   // offset 0x10
};

/* Helper name unproven */
static inline void LoadWindow(FadeWindow* w, ValueNode* node) {
    f32 g = node->GetFloat("gain", 1.0f);
    f32 t4 = node->GetFloat("t4", 110000.0f);
    f32 t3 = node->GetFloat("t3", 100000.0f);
    f32 t2 = node->GetFloat("t2", -100000.0f);
    f32 t1 = node->GetFloat("t1", -110000.0f);
    w->lo = t2;
    w->hi = t3;
    w->invLo = 1.0f / (t2 - t1);
    w->invHi = 1.0f / (t4 - t3);
    w->gain = g;
}

struct EngineSample {
    GameSound* snd;  // offset 0x0
    f32 invRpm;      // offset 0x4
    FadeWindow rpm;      // offset 0x8
    FadeWindow throttle; // offset 0x1C
    f32 level;       // offset 0x30
};

extern "C" void UpdateEngineSoundFade(void);

const char* gDefaultEngineSoundName = "Mus68.val";  // default engine sound file
f32 gEngineVolume = 0.63f;               // engine volume
f32 gEngineSoundFade;  // engine fade
s32 gEngineSoundCount;  // engine sounds

class EngineSound {
public:
    void UpdateSample(f32 engine_rpm, EngineSample* sample, f32 t, f32 vol);
    EngineSound(Car* car) {
        if (gEngineSoundCount == 0) {
            StartFadeTask();
        }
        gEngineSoundCount++;
        ValueNode* child;
        this->car = car;
        count = 0;
        ValueTable* table = LoadValueTable(
            car->setup->values->FindChild("EngineNormal")->GetString("engine_sound", gDefaultEngineSoundName));
        ValueNode* global = table->FindChild("global");
        rpmFactor = global->GetFloat("rpm_factor", 1.0f);
        focusVolume = global->GetFloat("focus_volume");
        otherVolume = 0.9f * focusVolume;
        for (int i = 0; (child = table->GetChild(i)) != NULL; i++) {
            if (strcmp(child->GetName(), "sample") == 0) {
                EngineSample* sample = &samples[count++];
                memset(sample, 0, sizeof(EngineSample));
                const char* name = child->GetValue("sound");
                if (this->car->kind != kCarPlayer) {
                    sample->snd = Create3DSound(name, 3, this->car->vel, car->pos);
                } else {
                    Sound2D* sound = CreateSound2D(name, 2);
                    if (sound) {
                        if (LeagueGetPlayerCount() == 2) {
                            if (!(this->car->flags & 3)) {
                                sound->SetPan(-1.0f);
                            } else {
                                sound->SetPan(1.0f);
                            }
                        }
                        sound->SetDepth(0.0f);
                    }
                    sample->snd = sound;
                }
                sample->level = 0.0f;
                if (!sample->snd) {
                    DebugPrint("engsnd: skipping %s", name);
                    count--;
                } else {
                    sample->snd->player = car->player;
                    LoadWindow(&sample->throttle, child->FindChild("throttle"));
                    LoadWindow(&sample->rpm, child->FindChild("rpm"));
                    sample->invRpm = 1.0f / child->GetFloat("sample_rpm");
                }
            }
        }
        FreeValueTable(table);
        rpm = 0.0f;
        fadeIn = 0.0f;
    }
    virtual ~EngineSound(void);
    static void StartFadeTask(void);
    virtual void Update(int muted);

    EngineSample samples[6];  // offset 0x4
    s32 count;                // offset 0x13C
    Car* car;                 // offset 0x140
    f32 focusVolume;          // offset 0x144
    f32 otherVolume;          // offset 0x148
    f32 rpmFactor;            // offset 0x14C
    f32 rpm;                  // offset 0x150
    f32 fadeIn;               // offset 0x154
};

// Excitebots has these two statements as a function of their own, with the count test in the constructor.
/* Helper name unproven */
inline void EngineSound::StartFadeTask(void) {
    gEngineSoundFade = 0.0f;
    RegisterBackgroundTask(UpdateEngineSoundFade, "engsnd");
}

static inline f32 Smooth(f32 a) {
    return (3.0f - 2.0f * a) * Sq(a);
}

extern "C" {

EngineSound* CreateEngineSound(Car* car) { return new ("eng_snd") EngineSound(car); }

void UpdateEngineSoundFade(void) {
    int quiet = 0;
    if (IsLoadingActive() || IsArenaOver()) {
        quiet = 1;
    }
    if (quiet) {
        gEngineSoundFade = MaxF(0.0f, gEngineSoundFade - 1.0f / 59.94f);
    } else {
        gEngineSoundFade = MinF(gEngineVolume, gEngineSoundFade + 1.0f / 59.94f);
    }
}

}  // extern "C"

EngineSound::~EngineSound(void) {
    for (int i = 0; i < count; i++) {
        delete samples[i].snd;
    }
    if (--gEngineSoundCount == 0) {
        RemoveBackgroundFunction(UpdateEngineSoundFade);
    }
}


// Level of x in a fade window (name unproven).
static inline f32 RangeGain(const FadeWindow& w, f32 x) {
    f32 a = 1.0f;
    if (x < w.lo) {
        a = (w.lo - x) * w.invLo;
        a = 1.0f - ((1.0f < a) ? 1.0f : a);
    } else if (x > w.hi) {
        a = (x - w.hi) * w.invHi;
        a = 1.0f - ((1.0f < a) ? 1.0f : a);
    }
    f32 s = Smooth(a);
    return s * w.gain;
}

/* Helper name unproven */
inline void EngineSound::UpdateSample(f32 engine_rpm, EngineSample* sample, f32 t, f32 vol) {
    f32 level = gEngineSoundFade * RangeGain(sample->rpm, engine_rpm) * RangeGain(sample->throttle, t);
    sample->snd->PlayLoop();
    f32 pitch = engine_rpm * sample->invRpm;
    sample->snd->SetPitch(pitch);
    f32 level_delta = level - sample->level;
    if (0.2f < level_delta) {
        level_delta = 0.2f;
    }
    level_delta = (level_delta > -0.2f) ? level_delta : -0.2f;
    sample->level += level_delta;
    sample->snd->SetVolume((0.5f + 0.5f * fadeIn) * (sample->level * vol));
}

void EngineSound::Update(int muted) {
    f32 engine_rpm;
    f32 t;
    s32 car_index;
    f32 rpmv = car->rpm;
    f32 rScaled = rpmFactor * rpmv;
    rpm = rScaled;
    fadeIn = Lerp(fadeIn, 1.0f, 0.05f);
    engine_rpm = rpm;
    t = car->throttle;
    int local = 0;
    int n = GetPhysViewCount();
    for (int i = 0; i < n; i++) {
        car_index = car->player;
        int owner = GetCameraTarget(i);
        if (owner == car_index) {
            local = 1;
            break;
        }
    }
    f32 vol = local ? focusVolume : otherVolume;
    if (muted) {
        vol = 0.0f;
    }
    EngineSample* sample = samples;
    for (int i = 0; i < count; sample++, i++) {
        UpdateSample(engine_rpm, sample, t, vol);
    }
}
