// Code 0x8020DE74-0x8020F3AC, imported verbatim from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_8020DE74_.c), where its functions match exactly.
// CLEANUP: automated-decompiler source with raw offsets and placeholder types; rewrite with real types
// before the PC port. Tricks are tagged MATCHING-AID.
#include "types.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/carbody.h"
#include "game/sound.h"
#include "game/carsound.h"
#include "game/gamedb.h"
#include "game/mathutil.h"

// Compiled as C++ (2026-11-03): the unit owns a ModuleTag, registered by its static initializer (the 8-byte
// function after the code, formerly the separate split unk_8020F3AC). The functions keep C linkage.

extern "C" {
// Code of main that had no source file yet: decomp.wtf gave it this one.
// split_file divides it into the game's real files (file_status shows its range).


extern "C++" void *operator new(unsigned long size, const char *tag);
extern "C" void *memset(void *, int, unsigned long);
extern "C" void SafeSprintf(char *, int, const char *, ...);
extern "C" GameSound *Create3DSound(const char *name, int cls, void *vel, void *pos);
extern "C" GameSound *CreateSoundDash(const char *name, int cls, s32 player, int on);

namespace {  // private to this file: CarBody reaches it only through CreateCarSound and CarSoundBase
class CarSound : public CarSoundBase {  /* Helper name unproven */
public:
    CarSound(CarBody *vehicle);
    virtual ~CarSound();        // 0x08
    virtual void Update();      // 0x0C
    virtual void Reset();       // 0x10
    virtual void vf14();
    virtual void vf18();
    virtual void vf1C();
    virtual void vf20();
    virtual void vf24();
    virtual void vf28();
    virtual void Land(float sink);  // 0x2C
    virtual void vf30();
    virtual void vf34();
    virtual void vf38();

    CarBody *vehicle;  /* 0x04 */
    GameSound *backfire;
    GameSound *boostSound;          /* 0x0C: the one picked from boostSounds[] */
    GameSound *boostSounds[2];     /* 0x10 */
    GameSound *manualBoost;     /* 0x18 */
    GameSound *land, *badLand, *niceLand, *waterBounce, *turboTap;
    GameSound *airSound;            /* 0x30 */
    GameSound *waterDrive;         /* 0x34 */
    GameSound *waterIn;           /* 0x38 */
    GameSound *waterOut;        /* 0x3C */
    GameSound *dirtSkid;          /* 0x40 */
    GameSound *waterSink;
    GameSound *heatBeep;          /* 0x48 */
    GameSound *overheat;           /* 0x4C */
    GameSound *overheatStart;
    GameSound *invulnerable;          /* 0x54 */
    unsigned char started;   /* 0x58 */
    long boostSoundCount;         /* 0x5C */
    float driftTime;         /* 0x60 */
    float flashLevel;        /* 0x64 */
    float speedAlpha;        /* 0x68 */
    float boostLevel;        /* 0x6C */
    unsigned char underwater;/* 0x70 */
    unsigned char b71;
    unsigned char startPending; /* 0x72 */
};
}  // namespace

// Builds the sound parts for a vehicle; the extra ones exist only for the 'PCAR' type.
inline CarSound::CarSound(CarBody *vehicle) {
    s32 player;
    void *vel;
    bool isCar;
    char buf[0x20];
    unsigned long i;
    void *pos;

    this->vehicle = vehicle;
    vel = &vehicle->vel;
    pos = &vehicle->mtx.pos;
    player = vehicle->index;
    const long type = vehicle->type;
    isCar = type == 0x50434152;
    if (isCar) {
        this->waterBounce = Create3DSound("waterbounce.sfx", 5, vel, pos);
        this->airSound = Create3DSound("airtime.sfx", 8, vel, pos);
    } else {
        this->waterBounce = 0;
        this->airSound = 0;
    }
    this->backfire = Create3DSound("backfire.sfx", 5, vel, pos);
    this->boostSoundCount = 0;
    memset(this->boostSounds, 0, 8);
    this->boostSound = 0;
    for (i = 0; i < 2; i++) {
        SafeSprintf(buf, 0x20, "boost%d.sfx", i + 1);
        this->boostSounds[i] = Create3DSound(buf, 5, vel, pos);
        if (this->boostSounds[i] == 0) break;
        this->boostSounds[i]->player = player;
        this->boostSounds[i]->SetPitch(1.0f);
        this->boostSound = this->boostSounds[i];
        this->boostSoundCount++;
    }
    if (isCar) {
        this->manualBoost = Create3DSound("boost_manual.sfx", 5, vel, pos);
    } else {
        this->manualBoost = 0;
    }
    if (this->backfire != 0) {
        this->backfire->player = player;
        this->backfire->SetPitch(2.0f);
    }
    if (this->waterBounce != 0) this->waterBounce->player = player;
    if (this->airSound != 0) this->airSound->player = player;
    if (isCar) {
        this->land = Create3DSound("car_gnd1.sfx", 5, vel, pos);
    } else {
        this->land = 0;
    }
    this->badLand = Create3DSound("badland.sfx", 5, vel, pos);
    this->waterDrive = Create3DSound("waterdrive.sfx", 5, vel, pos);
    if (isCar) {
        this->waterIn = Create3DSound("water_in.sfx", 5, vel, pos);
        this->waterOut = Create3DSound("water_out.sfx", 5, vel, pos);
    } else {
        this->waterIn = 0;
        this->waterOut = 0;
    }
    if (this->waterDrive != 0) this->waterDrive->player = player;
    if (this->waterIn != 0) this->waterIn->player = player;
    if (this->waterOut != 0) this->waterOut->player = player;
    this->dirtSkid = Create3DSound("dirtskid.sfx", 5, vel, pos);
    if (this->dirtSkid != 0) this->dirtSkid->player = player;
    if (isCar) {
        this->niceLand = Create3DSound("niceland.sfx", 5, vel, pos);
        this->turboTap = Create3DSound("boost_turbotap.sfx", 5, vel, pos);
        this->heatBeep = CreateSoundDash("heatbeep.sfx", 1, player, 2);
        this->overheat = CreateSoundDash("overheat.sfx", 1, player, 2);
        this->overheatStart = CreateSoundDash("overheat_start.sfx", 1, player, 2);
        this->waterSink = CreateSoundDash("watersink.sfx", 1, player, 0);
        this->invulnerable = CreateSoundDash("invulnerable.sfx", 1, player, 0);
    } else {
        this->niceLand = 0;
        this->turboTap = 0;
        this->heatBeep = 0;
        this->overheat = 0;
        this->overheatStart = 0;
        this->waterSink = 0;
        this->invulnerable = 0;
    }
    this->driftTime = 0.0f;
    this->underwater = 0;
    this->flashLevel = 0.0f;
    this->speedAlpha = 0.0f;
    this->boostLevel = 0.0f;
    this->started = 0;
    this->startPending = 0;
    this->b71 = (FindVehicle(vehicle->ident.vehicle)->flags >> 2) & 1;
}

extern "C" void *CreateCarSound(CarBody *vehicle) {
    return new ("carsnd") CarSound(vehicle);
}

CarSound::~CarSound() {
    unsigned long i;
    if (backfire != 0) delete backfire;
    for (i = 0; i < 2; i++) {
        if (boostSounds[i] != 0) delete boostSounds[i];
    }
    if (manualBoost != 0) delete manualBoost;
    if (waterBounce != 0) delete waterBounce;
    if (airSound != 0) delete airSound;
    if (land != 0) delete land;
    if (badLand != 0) delete badLand;
    if (niceLand != 0) delete niceLand;
    if (turboTap != 0) delete turboTap;
    if (heatBeep != 0) delete heatBeep;
    if (overheat != 0) delete overheat;
    if (overheatStart != 0) delete overheatStart;
    if (waterSink != 0) delete waterSink;
    if (waterDrive != 0) delete waterDrive;
    if (waterIn != 0) delete waterIn;
    if (waterOut != 0) delete waterOut;
    if (dirtSkid != 0) delete dirtSkid;
    if (invulnerable != 0) delete invulnerable;
}


typedef ValVec3 HudVec;

extern float __float_epsilon[];
extern float gPhysicsTime;
extern "C" int RandomInt(int a, int b);
extern "C" int GetPhysViewCount(void);
extern "C" int IsChalListOpen(void);
extern "C" float GetGroundHeightKeepHint(short *cell, float x, float z);
extern "C" void SetRaceMusicFadeTarget(float);
extern "C" long HasTrackMusic(void);
extern "C" long HasNoTrackMusic(void);
extern "C" int HasWater(void);
extern "C" float GetWaterHeight(void);

static inline void HudXform(HudVec *out, const HudVec *in, const float *m) {
    if (out == in) {
        float x = Dot3(in->x, m[0], in->y, m[3], in->z, m[6]);
        float y = Dot3(in->x, m[1], in->y, m[4], in->z, m[7]);
        float z = Dot3(in->x, m[2], in->y, m[5], in->z, m[8]);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m[0], in->y, m[3], in->z, m[6]);
        out->y = Dot3(in->x, m[1], in->y, m[4], in->z, m[7]);
        out->z = Dot3(in->x, m[2], in->y, m[5], in->z, m[8]);
    }
}

// Per-frame sound update.

void CarSound::Update() {
    bool boosting;
    CarBody *v;
    int underwater;
    CbWheel *wheel;
    bool single;
    int k;

    if (invulnerable != 0) {
        int begin = 0;
        if (!b71 && startPending) {
            begin = 1;
        }
        if (begin) {
            if (started) {
                invulnerable->Stop();
                started = 0;
            } else {
                invulnerable->Play();
                started = 1;
                startPending = 0;
            }
        } else {
            int moving = vehicle->turboTimeLeft > __float_epsilon[0];
            if (!moving) {
                started = 0;
                invulnerable->Stop();
            }
        }
    }

    if (this->heatBeep != 0) {
        float base;
        float t;
        float step;
        v = vehicle;
        base = v->usingBoost == 0 ? 0.75f : 0.66f;
        t = MaxF(MinF(1.0f, InvLerp(base, 0.05f + base, v->engineHeat)), 0.0f);
        step = Lerp(0.0f, 1.0f, t) - boostLevel;
        step = 0.1f < step ? 0.1f : step;
        step = step > -0.1f ? step : -0.1f;
        boostLevel += step;
        if (boostLevel > 0.01f) {
            this->heatBeep->SetVolume(boostLevel);
            this->heatBeep->PlayLoop();
        } else {
            this->heatBeep->Stop();
        }
    }

    if (boostSound != 0) {
        int hit = vehicle->boostTime > 0.001f;
        if (hit) {
            flashLevel = 1.0f;
        } else {
            float f = flashLevel - 4.0f * 0.016683351f;
            flashLevel = 0.0f > f ? 0.0f : f;
        }
        if (hit || flashLevel > 0.001f) {
            if (!boostSound->playing) {
                int i;
                for (i = 0; i < boostSoundCount; i++) {
                    boostSounds[i]->Stop();
                }
                boostSound = boostSounds[RandomInt(6, boostSoundCount)];
            }
            boostSound->SetVolume(flashLevel);
            boostSound->SetPitch(1.0f);
            boostSound->PlayLoop();
        } else {
            boostSound->Stop();
        }
    }

    if (manualBoost != 0) {
        v = vehicle;
        int enabled = v->usingBoost;
        speedAlpha = 1.0f;
        if (enabled) {
            float x = v->engineHeat;
            float level;
            manualBoost->PlayLoop();
            level = 0.75f + 0.75f * (x * x);
            manualBoost->SetVolume(speedAlpha);
            manualBoost->SetPitch(level);
        } else {
            manualBoost->Stop();
        }
    }

    if (airSound != 0) {
        float speed;
        float ground;
        float mag;
        float inv;
        speed = vehicle->airTime;
        if (speed > 0.25f) {
            float a = LerpRange(Mph(40.0f), Mph(100.0f), 0.0f, 1.0f, vehicle->speed);
            float b = LerpRange(0.25f, 3.0f, 0.0f, 1.0f, speed);
            airSound->SetVolume(b * a);
            airSound->PlayLoop();
        } else {
            airSound->Stop();
        }
        ground = GetGroundHeightKeepHint((short *)&vehicle->hint, vehicle->mtx.pos.x, vehicle->mtx.pos.z);
        HudVec dir = vehicle->vel;
        mag = PSVECMag(&dir);
        mag = mag > 0.01f ? mag : 0.01f;
        inv = 1.0f / mag;
        dir.x *= inv;
        dir.y *= inv;
        dir.z *= inv;
        single = GetPhysViewCount() == 1;
        boosting = 0;
        if (!IsChalListOpen() && single && vehicle->mtx.pos.y - ground > 75.0f && speed > 1.35f &&
            dir.y > -0.3f && (!HasTrackMusic() || HasNoTrackMusic())) {
            boosting = 1;
        }
        if (boosting) {
            SetRaceMusicFadeTarget(LerpRange(2.2f, 3.0f, 1.0f, 0.2f, speed));
        } else if (speed < 0.25f) {
            SetRaceMusicFadeTarget(1.0f);
        }
    }

    if (overheat != 0) {
        float x = vehicle->overheatTime;
        int on = x > 0.0f;
        if (on) {
            if (x > 0.5f) {
                overheat->SetVolume(1.0f);
            } else {
                overheat->SetVolume(LerpRange(0.5f, 0.0f, 1.0f, 0.0f, x));
            }
            overheat->PlayLoop();
        } else {
            overheat->Stop();
        }
    }

    underwater = 0;
    wheel = vehicle->wheels;
    for (k = 0; k < 4; k++) {
        HudVec p;
        v = vehicle;
        HudVec *in = (HudVec *)wheel->local;
        HudXform(&p, in, (float *)&v->mtx);
        p.x += v->mtx.pos.x;
        p.y += v->mtx.pos.y;
        p.z += v->mtx.pos.z;
        if (p.y < GetWaterHeight()) {
            underwater = 1;
            break;
        }
        wheel++;
    }

    if (waterDrive != 0 && HasWater()) {
        if (underwater) {
            float splashSpeedScale = 0.44444445f;
            float verticalSpeed = vehicle->speed;
            float s = splashSpeedScale * verticalSpeed;
            waterDrive->SetVolume(LerpRange(0.0f, 20.0f, 0.0f, 0.9f, s));
            waterDrive->SetPitch(LerpRange(0.0f, 85.0f, 1.0f, 1.45f, s));
            waterDrive->PlayLoop();
        } else {
            waterDrive->Stop();
        }
    }
    if (waterIn != 0 && HasWater() && underwater && !this->underwater) {
        waterIn->Play();
    }
    if (waterOut != 0 && HasWater() && this->underwater && !underwater && gPhysicsTime > 0.1f) {
        waterOut->Play();
    }
    this->underwater = underwater;

    if (dirtSkid != 0) {
        int shown = 0;
        float spd;
        v = vehicle;
        spd = v->speed;
        if (FAbs(v->f2690) <= __float_epsilon[0] && spd > 5.0f && v->airborne > 1 &&
            !underwater) {
            float dot = FAbs(PSVECDotProduct(&v->vel, (HudVec *)&v->mtx));
            float lim = spd * (FAbs(driftTime) <= __float_epsilon[0] ? 0.35f : 0.15f);
            shown = dot > lim;
            if (shown) {
                float t = MaxF(MinF(1.0f, 5.0f * (dot / lim - 1.0f)), 0.0f);
                float fade = 3.0f * driftTime;
                fade = fade < 1.0f ? fade : 1.0f;
                dirtSkid->SetVolume(0.4f * (t * fade));
                dirtSkid->PlayLoop();
                driftTime += 0.016683351f;
            }
        }
        if (!shown) {
            dirtSkid->Stop();
            driftTime = 0.0f;
        }
    }
}


extern "C++" long IsReplayScreenActive(void);  /* replay.cpp (C++ linkage) */
extern void RouteSoundToPlayer(void *, void *, long);

// Applies the current mode (0 while IsReplayScreenActive is set, otherwise 2) to the three optional parts.
void CarSound::Reset() {
    void *owner = (void *)vehicle->index;
    long busy = IsReplayScreenActive();
    long mode = 2;
    if (busy) mode = 0;
    if (heatBeep != 0)
        RouteSoundToPlayer(heatBeep, owner, mode);
    if (overheat != 0)
        RouteSoundToPlayer(overheat, owner, mode);
    if (overheatStart != 0)
        RouteSoundToPlayer(overheatStart, owner, mode);
}

void CarSound::vf14() {
    if (overheatStart != 0) {
        overheatStart->Play();
    }
}

void CarSound::vf18() {
    if (waterBounce != 0) {
        waterBounce->Play();
    }
}

void CarSound::vf1C() {
    if (backfire != 0) {
        backfire->SetVolume(1.0f);
        backfire->Play();
    }
}
void CarSound::Land(float farg0) {
    if (land != 0) {
        land->SetVolume(LerpRange(5.0f, 20.0f, 0.2f, 0.8f, farg0));
        land->Play();
    }
}

void CarSound::vf20() {
    if (niceLand != 0) {
        niceLand->Play();
    }
}

void CarSound::vf24() {
    if (badLand != 0) {
        badLand->Play();
    }
}
void CarSound::vf28() {
    if (turboTap != 0) {
        turboTap->Play();
    }
}
void CarSound::vf30() {
    if (waterSink != 0) {
        waterSink->Play();
    }
}
void CarSound::vf34() {

}

void CarSound::vf38() {
    startPending = 1;
}

// .data (0x8033C7A0-0x8033C940): the constructor's sound-name strings, then the compiler's vtables for CarSound
// (0x8033C8C4) and the abstract CarSoundBase (0x8033C900: its inline dtor fn_801837DC, then 12 pure slots = zeros),
// then 4 bytes of alignment padding.



}  // extern "C"
