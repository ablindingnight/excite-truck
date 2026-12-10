// Engine sounds (0x80209448-0x80209D4C): a car's engine samples from its engine sound file, each
// faded in and out by rpm and throttle windows and pitched by rpm, louder for the local player's
// car, and all faded out while loading or after the race. Names are guesses apart from the keys and
// messages.
// The fade runs as the "engsnd" background task. Talks to: sound, bg, loading.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/sound.h"
#include "game/mathutil.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
int strcmp(const char* a, const char* b);
void DebugPrint(const char* fmt, ...);  // debug print
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
void RegisterBackgroundTask(void (*fn)(void), const char* name);
void RemoveBackgroundFunction(void (*fn)(void));
int IsArenaOver(void);   // race over
int GetPhysViewCount(void);   // local players
int GetCameraTarget(int i);  // local player's car
int LeagueGetPlayerCount(void);   // sound output mode
}

int IsLoadingActive(void);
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
static inline void LoadWindow(FadeWindow* w, ValueNode* n) {
    f32 g = n->GetFloat("gain", 1.0f);
    f32 t4 = n->GetFloat("t4", 110000.0f);
    f32 t3 = n->GetFloat("t3", 100000.0f);
    f32 t2 = n->GetFloat("t2", -100000.0f);
    f32 t1 = n->GetFloat("t1", -110000.0f);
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
    void UpdateSample(f32 r, EngineSample* e, f32 t, f32 vol);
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
                EngineSample* e = &samples[count++];
                memset(e, 0, sizeof(EngineSample));
                const char* name = child->GetValue("sound");
                if (this->car->kind != kCarPlayer) {
                    e->snd = Create3DSound(name, 3, this->car->vel, car->pos);
                } else {
                    Sound2D* s = CreateSound2D(name, 2);
                    if (s) {
                        if (LeagueGetPlayerCount() == 2) {
                            if (!(this->car->flags & 3)) {
                                s->SetPan(-1.0f);
                            } else {
                                s->SetPan(1.0f);
                            }
                        }
                        s->SetDepth(0.0f);
                    }
                    e->snd = s;
                }
                e->level = 0.0f;
                if (!e->snd) {
                    DebugPrint("engsnd: skipping %s", name);
                    count--;
                } else {
                    e->snd->player = car->player;
                    LoadWindow(&e->throttle, child->FindChild("throttle"));
                    LoadWindow(&e->rpm, child->FindChild("rpm"));
                    e->invRpm = 1.0f / child->GetFloat("sample_rpm");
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


/* Helper name unproven */
inline void EngineSound::UpdateSample(f32 r, EngineSample* e, f32 t, f32 vol) {
    f32 a = 1.0f;
    if (r < e->rpm.lo) {
        a = (e->rpm.lo - r) * e->rpm.invLo;
        a = 1.0f - ((1.0f < a) ? 1.0f : a);
    } else if (r > e->rpm.hi) {
        a = (r - e->rpm.hi) * e->rpm.invHi;
        a = 1.0f - ((1.0f < a) ? 1.0f : a);
    }
    f32 sa = Smooth(a);
    f32 ga = sa * e->rpm.gain;
    f32 b = 1.0f;
    if (t < e->throttle.lo) {
        b = (e->throttle.lo - t) * e->throttle.invLo;
        b = 1.0f - ((1.0f < b) ? 1.0f : b);
    } else if (t > e->throttle.hi) {
        b = (t - e->throttle.hi) * e->throttle.invHi;
        b = 1.0f - ((1.0f < b) ? 1.0f : b);
    }
    f32 sb = Smooth(b);
    f32 gb = sb * e->throttle.gain;
    const struct { f32 value; } masterGain = {gEngineSoundFade * ga};
    f32 level = masterGain.value * gb;
    e->snd->PlayLoop();
    f32 pitch = r * e->invRpm;
    e->snd->SetPitch(pitch);
    f32 d = level - e->level;
    if (0.2f < d) {
        d = 0.2f;
    }
    d = (d > -0.2f) ? d : -0.2f;
    e->level += d;
    e->snd->SetVolume((0.5f + 0.5f * fadeIn) * (e->level * vol));
}

void EngineSound::Update(int muted) {
    f32 r;
    f32 t;
    s32 me;
    f32 rpmv = car->rpm;
    f32 rScaled = rpmFactor * rpmv;
    rpm = rScaled;
    fadeIn = Lerp(fadeIn, 1.0f, 0.05f);
    r = rpm;
    t = car->throttle;
    int local = 0;
    int n = GetPhysViewCount();
    for (int i = 0; i < n; i++) {
        me = car->player;
        int owner = GetCameraTarget(i);
        if (owner == me) {
            local = 1;
            break;
        }
    }
    f32 vol = local ? focusVolume : otherVolume;
    if (muted) {
        vol = 0.0f;
    }
    EngineSample* e = samples;
    for (int i = 0; i < count; e++, i++) {
        UpdateSample(r, e, t, vol);
    }
}
