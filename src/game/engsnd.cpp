// Truck engine sounds. A truck's EngineNormal settings select mus68.val (default) or 4tuned.val, and each of
// these defines five engine loops.
// At load time player trucks get 2D sound, panned left for player one and right for player two in Versus.
// Other trucks get 3D sound at the truck. Changing drivers later leaves that choice intact.
// Each update uses focus_volume if any camera targets the truck and 90% of it otherwise, ignoring nonfocus_volume.
// A disabled truck's engine goes silent while its loops keep updating. Each loop's base pitch multiplier
// is engine rpm times the table's scale (0.52 for mus68 or 1 for 4tuned), divided by the loop's reference rpm.
// For 3D engines, motion toward or away from the listener can shift the pitch again.
// The shared fade times the rpm and requested throttle gains gives the target level. Each loop's level
// moves by at most 0.2 per update. The first engine starts the fade task and the last removes it.
// The fade heads toward zero during loading unless skipped, or once the event has stayed complete for over
// four seconds. Otherwise it rises toward 0.63.
// Talks to: carbody, cammgr, raceload, sound, loading, amaster, bg.
#include "game/bg.h"
#include "game/amaster.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/valvec3.h"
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



#include "game/carres.h"
#include "game/cartypes.h"
#include "game/carbody.h"
#include "game/engsnd.h"
#include "game/maxf.h"


// Reads t1 through t4 and gain into a fade window, defaulting to -110000, -100000, 100000, 110000 and 1.
static inline void LoadWindow(FadeWindow* w, ValueNode* node) {
    w->Init(node->GetFloat("t1", -110000.0f), node->GetFloat("t2", -100000.0f), node->GetFloat("t3", 100000.0f),
            node->GetFloat("t4", 110000.0f), node->GetFloat("gain", 1.0f));
}

void UpdateEngineSoundFade(void);

const char* gDefaultEngineSoundName = "Mus68.val";  // default engine sound file
f32 gEngineVolume = 0.63f;               // engine volume
f32 gEngineSoundFade;  // engine fade
s32 gEngineSoundCount;  // engine sounds

// Loads the car's engine sound file (EngineNormal's engine_sound, else Mus68.val): a sound per "sample" child (2D
// for a kCarPlayer car, else 3D) with rpm and throttle windows; the first one starts the "engsnd" task.
inline EngineSound::EngineSound(CarBody* car) {
    if (gEngineSoundCount == 0) {
        StartFadeTask();
    }
    gEngineSoundCount++;
    ValueNode* child;
    this->car = car;
    count = 0;
    ValueTable* table = LoadValueTable(
        car->layout->physics->FindChild("EngineNormal")->GetString("engine_sound", gDefaultEngineSoundName));
    ValueNode* global = table->FindChild("global");
    rpmFactor = global->GetFloat("rpm_factor", 1.0f);
    focusVolume = global->GetFloat("focus_volume");
    otherVolume = 0.9f * focusVolume;
    for (int i = 0; (child = table->GetChild(i)) != NULL; i++) {
        if (strcmp(child->GetName(), "sample") == 0) {
            EngineSample* sample = &samples[count++];
            memset(sample, 0, sizeof(EngineSample));
            const char* name = child->GetValue("sound");
            if (this->car->def.type != kCarPlayer) {
                sample->snd = Create3DSound(name, kSndClassEngine, &this->car->vel, &car->mtx.pos);
            } else {
                Sound2D* sound = CreateSound2D(name, kSndClassEngine2D);
                if (sound) {
                    if (LeagueGetPlayerCount() == 2) {
                        if (!(this->car->def.flags & 3)) {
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
                sample->snd->player = car->index;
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

// Zeros the shared engine sound fade and registers its background update.
inline void EngineSound::StartFadeTask(void) {
    gEngineSoundFade = 0.0f;
    RegisterBackgroundTask(UpdateEngineSoundFade, "engsnd");
}

// Smooths the fade factor with the cubic a * a * (3 - 2 * a) without clamping the input.
static inline f32 Smooth(f32 a) {
    return (3.0f - 2.0f * a) * Sq(a);
}

// Allocates engine sound for the car being initialized, including cars driven by the AI.
EngineSound* CreateEngineSound(CarBody* car) { return new ("eng_snd") EngineSound(car); }

// Background task for EngineSound::StartFadeTask. Fades toward zero while
// loading without a skip or after four seconds of continuous completion, otherwise toward engine volume.
void UpdateEngineSoundFade(void) {
    int quiet = IsLoadingWaiting() || IsArenaOver();
    if (quiet) {
        gEngineSoundFade = MaxF(0.0f, gEngineSoundFade - kFrameTime);
    } else {
        gEngineSoundFade = MinF(gEngineVolume, gEngineSoundFade + kFrameTime);
    }
}

// When CarBody releases its engine sound, deletes the sample sounds and
// removes the fade task if this was the last instance.
EngineSound::~EngineSound(void) {
    for (int i = 0; i < count; i++) {
        delete samples[i].snd;
    }
    if (--gEngineSoundCount == 0) {
        RemoveBackgroundFunction(UpdateEngineSoundFade);
    }
}


// Level of x in a fade window.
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

// Update's step for one sample: keeps it looping, pitched by engine_rpm, moves its level at most 0.2 a call toward
// gEngineSoundFade times its rpm and throttle window gains, and sets its volume from that level, vol and fadeIn.
inline void EngineSound::UpdateSample(f32 engine_rpm, EngineSample* sample, f32 throttle, f32 vol) {
    f32 level = gEngineSoundFade * RangeGain(sample->rpm, engine_rpm) * RangeGain(sample->throttle, throttle);
    sample->snd->PlayLoop();
    f32 pitch = engine_rpm * sample->invRpm;
    sample->snd->SetPitch(pitch);
    f32 level_delta = level - sample->level;
    if (0.2f < level_delta) {
        level_delta = 0.2f;
    }
    level_delta = MaxF(level_delta, -0.2f);
    sample->level += level_delta;
    sample->snd->SetVolume((0.5f + 0.5f * fadeIn) * (sample->level * vol));
}

// Plays each sample looped, pitched by rpm and faded by gEngineSoundFade and its rpm and throttle windows, at
// a volume scaled by the camera focus factor and the truck's own fade-in. Muting keeps the loops running silently.
void EngineSound::Update(int muted) {
    f32 engine_rpm;
    f32 t;
    s32 car_index;
    f32 rpmv = car->engineRpm;
    f32 rScaled = rpmFactor * rpmv;
    rpm = rScaled;
    fadeIn = Lerp(fadeIn, 1.0f, 0.05f);
    engine_rpm = rpm;
    t = car->requested_drive_throttle;
    int local = 0;
    int n = GetPhysViewCount();
    for (int i = 0; i < n; i++) {
        car_index = car->index;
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
