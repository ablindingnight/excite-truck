// Code 0x8020DE74-0x8020F3AC, imported verbatim from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_8020DE74_.c), where its functions match exactly.
// CLEANUP: automated-decompiler source with raw offsets and placeholder types; rewrite with real types
// before the PC port. Tricks are tagged MATCHING-AID.
#include "types.h"
#include "game/common.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/carbody.h"
#include "game/sound.h"
#include "game/gamedb.h"
#include "game/mathutil.h"

// Compiled as C++ (2026-11-03): the unit owns a ModuleTag, registered by its static initializer (the 8-byte
// function after the code, formerly the separate split unk_8020F3AC). The functions keep C linkage.
ModuleTag lbl_8055EEA8;

extern "C" {
// Code of main that had no source file yet: decomp.wtf gave it this one.
// split_file divides it into the game's real files (file_status shows its range).

extern const float lbl_80563368;
extern const float lbl_80563370;
extern const float lbl_805633DC;
extern const float lbl_805633F4;
extern const float lbl_805633F8;
extern const float lbl_805633FC;

extern char lbl_8033C7A0[];
extern const float lbl_8056336C;
extern "C++" void *operator new(unsigned long size, const char *tag);
extern "C" void *memset(void *, int, unsigned long);
extern "C" void SafeSprintf(char *, int, const char *, ...);
extern "C" GameSound *Create3DSound(const char *name, int cls, void *vel, void *pos);
extern "C" GameSound *CreateSoundDash(const char *name, int cls, s32 player, int on);

// The vehicle's sound set (the heap tag is "carsnd"): CarBody owns it at 0x2584 and drives it through the 13
// virtual slots below. Class and method names are unproven (/* Helper name unproven */), except where carbody.cpp's
// CbFx view already names a slot (Update 0x0C, Reset 0x10, Land 0x2C).
class CarSoundBase {  /* Helper name unproven */
public:
    virtual ~CarSoundBase() {}  // fn_801837DC (its weak copy sits after ~CarBody)
    virtual void Update() = 0;  // the interface CarBody drives (pure slots are 0 in its table)
    virtual void Reset() = 0;
    virtual void vf14() = 0;
    virtual void vf18() = 0;
    virtual void vf1C() = 0;
    virtual void vf20() = 0;
    virtual void vf24() = 0;
    virtual void vf28() = 0;
    virtual void Land(float sink) = 0;
    virtual void vf30() = 0;
    virtual void vf34() = 0;
    virtual void vf38() = 0;
};

namespace {  // private to this file: CarBody reaches it only through CreateCarSound and its own view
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
        this->boostSounds[i]->SetPitch(lbl_80563368);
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
        this->backfire->SetPitch(lbl_8056336C);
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
    this->driftTime = lbl_80563370;
    this->underwater = 0;
    this->flashLevel = lbl_80563370;
    this->speedAlpha = lbl_80563370;
    this->boostLevel = lbl_80563370;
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
extern const float lbl_80563374, lbl_80563378, lbl_8056337C, lbl_80563380, lbl_80563384, lbl_80563388;
extern const float lbl_8056338C, lbl_80563390, lbl_80563394, lbl_80563398, lbl_8056339C, lbl_805633A0;
extern const float lbl_805633A4, lbl_805633A8, lbl_805633AC, lbl_805633B0, lbl_805633B4, lbl_805633B8;
extern const float lbl_805633BC, lbl_805633C0, lbl_805633C4, lbl_805633C8, lbl_805633CC, lbl_805633D0;
extern const float lbl_805633D4, lbl_805633D8, lbl_805633DC, lbl_805633E0, lbl_805633E4, lbl_805633E8;
extern const float lbl_805633EC, lbl_805633F0;
extern "C" int RandomInt(int a, int b);
extern "C" int GetPhysViewCount(void);
extern "C" int fn_801796C4(void);
extern "C" float GetGroundHeightKeepHint(short *cell, float x, float z);
extern "C" void SetRaceMusicFadeTarget(float);
extern "C" long HasTrackMusic(void);
extern "C" long HasNoTrackMusic(void);
extern "C" int HasWater(void);
extern "C" float GetWaterHeight(void);

static inline float HudClamp01(float t) {
    float r = lbl_80563368 < t ? lbl_80563368 : t;
    return r > lbl_80563370 ? r : lbl_80563370;
}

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
        base = v->usingBoost == 0 ? lbl_80563374 : lbl_80563378;
        t = HudClamp01((v->engineHeat - base) / ((lbl_8056337C + base) - base));
        step = (lbl_80563370 + t * lbl_80563368) - boostLevel;
        step = lbl_80563380 < step ? lbl_80563380 : step;
        step = step > lbl_80563384 ? step : lbl_80563384;
        boostLevel += step;
        if (boostLevel > lbl_80563388) {
            this->heatBeep->SetVolume(boostLevel);
            this->heatBeep->PlayLoop();
        } else {
            this->heatBeep->Stop();
        }
    }

    if (boostSound != 0) {
        int hit = vehicle->boostTime > lbl_8056338C;
        if (hit) {
            flashLevel = lbl_80563368;
        } else {
            float f = flashLevel - lbl_80563390;
            flashLevel = lbl_80563370 > f ? lbl_80563370 : f;
        }
        if (hit || flashLevel > lbl_8056338C) {
            if (!boostSound->playing) {
                int i;
                for (i = 0; i < boostSoundCount; i++) {
                    boostSounds[i]->Stop();
                }
                boostSound = boostSounds[RandomInt(6, boostSoundCount)];
            }
            boostSound->SetVolume(flashLevel);
            boostSound->SetPitch(lbl_80563368);
            boostSound->PlayLoop();
        } else {
            boostSound->Stop();
        }
    }

    if (manualBoost != 0) {
        v = vehicle;
        int enabled = v->usingBoost;
        speedAlpha = lbl_80563368;
        if (enabled) {
            float x = v->engineHeat;
            float level;
            manualBoost->PlayLoop();
            level = lbl_80563374 + lbl_80563374 * (x * x);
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
        if (speed > lbl_80563394) {
            float airGain = HudClamp01((vehicle->speed - lbl_80563398) / lbl_8056339C);
            float airGainScale = lbl_80563368;
            float a = lbl_80563370 + airGain * airGainScale;
            float airSpeedGain = HudClamp01((speed - lbl_80563394) / lbl_805633A0);
            float airSpeedScale = lbl_80563368;
            float b = lbl_80563370 + airSpeedGain * airSpeedScale;
            airSound->SetVolume(b * a);
            airSound->PlayLoop();
        } else {
            airSound->Stop();
        }
        ground = GetGroundHeightKeepHint((short *)&vehicle->hint, vehicle->mtx.pos.x, vehicle->mtx.pos.z);
        HudVec dir = *(HudVec *)&vehicle->vel;
        mag = PSVECMag(&dir);
        mag = mag > lbl_80563388 ? mag : lbl_80563388;
        inv = lbl_80563368 / mag;
        dir.x *= inv;
        dir.y *= inv;
        dir.z *= inv;
        single = GetPhysViewCount() == 1;
        boosting = 0;
        if (!fn_801796C4() && single && vehicle->mtx.pos.y - ground > lbl_805633A4 && speed > lbl_805633A8 &&
            dir.y > lbl_805633AC && (!HasTrackMusic() || HasNoTrackMusic())) {
            boosting = 1;
        }
        if (boosting) {
            float boostWeight = HudClamp01((speed - lbl_805633B0) / lbl_805633B4);
            float boostScale = lbl_805633B8;
            SetRaceMusicFadeTarget(lbl_80563368 + boostWeight * boostScale);
        } else if (speed < lbl_80563394) {
            SetRaceMusicFadeTarget(lbl_80563368);
        }
    }

    if (overheat != 0) {
        float x = vehicle->overheatTime;
        int on = x > lbl_80563370;
        if (on) {
            if (x > lbl_805633BC) {
                overheat->SetVolume(lbl_80563368);
            } else {
                float tiltWeight = HudClamp01((x - lbl_805633BC) / lbl_805633C0);
                float tiltScale = lbl_805633C4;
                overheat->SetVolume(lbl_80563368 + tiltWeight * tiltScale);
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
            float splashSpeedScale = lbl_805633C8;
            float verticalSpeed = vehicle->speed;
            float s = splashSpeedScale * verticalSpeed;
            float splashAlphaWeight = HudClamp01((s - lbl_80563370) / lbl_805633CC);
            float splashAlphaScale = lbl_805633D0;
            waterDrive->SetVolume(lbl_80563370 + splashAlphaWeight * splashAlphaScale);
            float splashLevelWeight = HudClamp01((s - lbl_80563370) / lbl_805633D4);
            float splashLevelScale = lbl_805633D8;
            waterDrive->SetPitch(lbl_80563368 + splashLevelWeight * splashLevelScale);
            waterDrive->PlayLoop();
        } else {
            waterDrive->Stop();
        }
    }
    if (waterIn != 0 && HasWater() && underwater && !this->underwater) {
        waterIn->Play();
    }
    if (waterOut != 0 && HasWater() && this->underwater && !underwater && gPhysicsTime > lbl_80563380) {
        waterOut->Play();
    }
    this->underwater = underwater;

    if (dirtSkid != 0) {
        int shown = 0;
        float spd;
        v = vehicle;
        spd = v->speed;
        if (FAbs(v->f2690) <= __float_epsilon[0] && spd > lbl_805633DC && v->airborne > 1 &&
            !underwater) {
            float dot = FAbs(PSVECDotProduct((HudVec *)&v->vel, (HudVec *)&v->mtx));
            float lim = spd * (FAbs(driftTime) <= __float_epsilon[0] ? lbl_805633E0 : lbl_805633E4);
            shown = dot > lim;
            if (shown) {
                float t = HudClamp01(lbl_805633DC * (dot / lim - lbl_80563368));
                float fade = lbl_805633E8 * driftTime;
                fade = fade < lbl_80563368 ? fade : lbl_80563368;
                dirtSkid->SetVolume(lbl_805633EC * (t * fade));
                dirtSkid->PlayLoop();
                driftTime += lbl_805633F0;
            }
        }
        if (!shown) {
            dirtSkid->Stop();
            driftTime = lbl_80563370;
        }
    }
}


extern "C++" long fn_80009C84(void);  /* replay.cpp (C++ linkage) */
extern void RouteSoundToPlayer(void *, void *, long);

// Applies the current mode (0 while fn_80009C84 is set, otherwise 2) to the three optional parts.
void CarSound::Reset() {
    void *owner = (void *)vehicle->index;
    long busy = fn_80009C84();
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
        backfire->SetVolume(lbl_80563368);
        backfire->Play();
    }
}
void CarSound::Land(float farg0) {
    if (land != 0) {
        float t = lbl_80563368;
        float r = (farg0 - lbl_805633DC) / lbl_805633F4;
        t = t < r ? t : r;
        t = t > lbl_80563370 ? t : lbl_80563370;
        float alpha = lbl_805633F8 + (t * lbl_805633FC);
        land->SetVolume(alpha);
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
extern const float lbl_80563368;
extern const float lbl_80563370;
extern const float lbl_805633DC;
extern const float lbl_805633F4;
extern const float lbl_805633F8;
extern const float lbl_805633FC;

// .data (0x8033C7A0-0x8033C940): the constructor's sound-name strings, then the compiler's vtables for CarSound
// (0x8033C8C4) and the abstract CarSoundBase (0x8033C900: its inline dtor fn_801837DC, then 12 pure slots = zeros),
// then 4 bytes of alignment padding.


// The unit's .sdata2 constants (0x80563368-0x80563400), in address order.
extern const float lbl_80563368 = 1.0f;
extern const float lbl_8056336C = 2.0f;
extern const float lbl_80563370 = 0.0f;
extern const float lbl_80563374 = 0.75f;
extern const float lbl_80563378 = 0.66f;
extern const float lbl_8056337C = 0.05f;
extern const float lbl_80563380 = 0.1f;
extern const float lbl_80563384 = -0.1f;
extern const float lbl_80563388 = 0.01f;
extern const float lbl_8056338C = 0.001f;
extern const float lbl_80563390 = 4.0f * 0.016683351f;
extern const float lbl_80563394 = 0.25f;
extern const float lbl_80563398 = Mph(40.0f);
extern const float lbl_8056339C = Mph(100.0f) - Mph(40.0f);
extern const float lbl_805633A0 = 2.75f;
extern const float lbl_805633A4 = 75.0f;
extern const float lbl_805633A8 = 1.35f;
extern const float lbl_805633AC = -0.3f;
extern const float lbl_805633B0 = 2.2f;
extern const float lbl_805633B4 = 3.0f - 2.2f;
extern const float lbl_805633B8 = -0.8f;
extern const float lbl_805633BC = 0.5f;
extern const float lbl_805633C0 = -0.5f;
extern const float lbl_805633C4 = -1.0f;
extern const float lbl_805633C8 = 0.44444445f;
extern const float lbl_805633CC = 20.0f;
extern const float lbl_805633D0 = 0.9f;
extern const float lbl_805633D4 = 85.0f;
extern const float lbl_805633D8 = 1.45f - 1.0f;
extern const float lbl_805633DC = 5.0f;
extern const float lbl_805633E0 = 0.35f;
extern const float lbl_805633E4 = 0.15f;
extern const float lbl_805633E8 = 3.0f;
extern const float lbl_805633EC = 0.4f;
extern const float lbl_805633F0 = 0.016683351f;
extern const float lbl_805633F4 = 15.0f;
extern const float lbl_805633F8 = 0.2f;
extern const float lbl_805633FC = 0.6f;

}  // extern "C"
