// Plays truck sounds for boosting, overheating, jumping, landing, skidding and driving through water.
// Each truck has its own sounds. Engine and tire noise are updated separately.
// A timed boost starts a loop that fades over a quarter second after the boost ends. Player trucks
// also have a manual boost sound that rises in pitch with heat. Their heat warning builds above
// 66 percent heat during manual boost or 75 percent otherwise. The overheat sound fades over its
// last half second. When race physics resets and trucks return to their starts, the game directs
// each player truck's three heat sounds to its player or, in replay, to the shared mix. Respawning skips this.
// Wind noise builds with speed and time aloft after a quarter second. With one view and no custom track,
// a high jump can quiet the race music. Both effects are for player trucks.
// One wheel below water level starts the water loop and stops the skid sound. Player trucks also
// get entry and exit sounds. An exit during the race's first tenth of a second is silent.
// Turbo can start the invulnerability sound on player trucks except the Crazy Monster Truck.
// Runs but does nothing: the game tries to load badland.sfx for bad landings. The US game lacks that sound.
// Unused: the player water bounce sound is created but never played.
// Originally imported from github.com/orangedude27/excite-truck (CC0), now typed C++.
// Talks to: carsound.h, carbody, sound, soundmgr, trackmusic, menumus, driver, ground, water.
#include "game/menumus.h"
#include "game/trackmusic.h"
#include "game/mem.h"
#include "game/physics.h"
#include <string.h>
#include "types.h"
#include "game/common.h"
#include "game/strfunc.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/ground.h"
#include "game/water.h"
#include "game/moduletag.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/carbody.h"
#include "game/sound.h"
#include "game/carsound.h"
#include "game/gamedb.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/replay.h"
#include "game/vec3_inl.h"

// Free exports use C linkage; CarSound members and the unit's ModuleTag static initializer use C++ linkage.

namespace {  // private to this file: CarBody reaches it only through CreateCarSound and CarSoundBase
class CarSound : public CarSoundBase {
public:
    CarSound(CarBody *vehicle);
    virtual ~CarSound();        // 0x08
    virtual void Update();      // 0x0C
    virtual void Reset();       // 0x10
    virtual void PlayOverheatStart();
    virtual void PlayWaterBounce();
    virtual void PlayBackfire();
    virtual void PlayNiceLand();
    virtual void PlayBadLand();
    virtual void PlayTurboTap();
    virtual void Land(float sink);  // 0x2C
    virtual void PlayWaterSink();
    virtual void vf34();
    virtual void QueueInvulnerableSound();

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
    float boostLoopVolume;   /* 0x64 */
    float speedAlpha;        /* 0x68 */
    float heatBeepVolume;    /* 0x6C */
    unsigned char underwater;/* 0x70 */
    unsigned char is_magical_car;
    unsigned char startPending; /* 0x72 */
};
}  // namespace

// Builds the sound parts for a vehicle; the extra ones exist only for the 'PCAR' type.
inline CarSound::CarSound(CarBody *vehicle) {
    s32 player;
    ValVec3 *vel;
    bool isCar;
    char buf[0x20];
    unsigned long i;
    ValVec3 *pos;

    this->vehicle = vehicle;
    vel = &vehicle->vel;
    pos = &vehicle->mtx.pos;
    player = vehicle->index;
    const long type = vehicle->type;
    isCar = type == 'PCAR';
    // Only player trucks load the water bounce, wind and normal landing sounds.
    // All trucks try to load the missing bad landing sound.
    if (isCar) {
        this->waterBounce = Create3DSound("waterbounce.sfx", kSndClassCrash, vel, pos);
        this->airSound = Create3DSound("airtime.sfx", kSndClassWind, vel, pos);
    } else {
        this->waterBounce = 0;
        this->airSound = 0;
    }
    this->backfire = Create3DSound("backfire.sfx", kSndClassCrash, vel, pos);
    this->boostSoundCount = 0;
    memset(this->boostSounds, 0, sizeof(this->boostSounds));
    this->boostSound = 0;
    for (i = 0; i < 2; i++) {
        SafeSprintf(buf, 0x20, "boost%d.sfx", i + 1);
        this->boostSounds[i] = Create3DSound(buf, kSndClassCrash, vel, pos);
        if (this->boostSounds[i] == 0) break;
        this->boostSounds[i]->player = player;
        this->boostSounds[i]->SetPitch(1.0f);
        this->boostSound = this->boostSounds[i];
        this->boostSoundCount++;
    }
    if (isCar) {
        this->manualBoost = Create3DSound("boost_manual.sfx", kSndClassCrash, vel, pos);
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
        this->land = Create3DSound("car_gnd1.sfx", kSndClassCrash, vel, pos);
    } else {
        this->land = 0;
    }
    this->badLand = Create3DSound("badland.sfx", kSndClassCrash, vel, pos);
    this->waterDrive = Create3DSound("waterdrive.sfx", kSndClassCrash, vel, pos);
    if (isCar) {
        this->waterIn = Create3DSound("water_in.sfx", kSndClassCrash, vel, pos);
        this->waterOut = Create3DSound("water_out.sfx", kSndClassCrash, vel, pos);
    } else {
        this->waterIn = 0;
        this->waterOut = 0;
    }
    if (this->waterDrive != 0) this->waterDrive->player = player;
    if (this->waterIn != 0) this->waterIn->player = player;
    if (this->waterOut != 0) this->waterOut->player = player;
    this->dirtSkid = Create3DSound("dirtskid.sfx", kSndClassCrash, vel, pos);
    if (this->dirtSkid != 0) this->dirtSkid->player = player;
    // PCAR also gets the nice landing and turbo tap sounds, plus the dashboard sounds (heat beep, overheat and its
    // start, water sink, invulnerable).
    if (isCar) {
        this->niceLand = Create3DSound("niceland.sfx", kSndClassCrash, vel, pos);
        this->turboTap = Create3DSound("boost_turbotap.sfx", kSndClassCrash, vel, pos);
        this->heatBeep = CreateSoundDash("heatbeep.sfx", kSndClassCountdown, player, 2);
        this->overheat = CreateSoundDash("overheat.sfx", kSndClassCountdown, player, 2);
        this->overheatStart = CreateSoundDash("overheat_start.sfx", kSndClassCountdown, player, 2);
        this->waterSink = CreateSoundDash("watersink.sfx", kSndClassCountdown, player, 0);
        this->invulnerable = CreateSoundDash("invulnerable.sfx", kSndClassCountdown, player, 0);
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
    this->boostLoopVolume = 0.0f;
    this->speedAlpha = 0.0f;
    this->heatBeepVolume = 0.0f;
    this->started = 0;
    this->startPending = 0;
    this->is_magical_car = (FindVehicle(vehicle->def.vehicle)->flags >> 2) & 1;
}

// Creates a CarSound for the supplied vehicle and returns it through the CarSoundBase interface.
CarSoundBase* CreateCarSound(CarBody* vehicle) {
    return new ("carsnd") CarSound(vehicle);
}

// Deletes each sound the constructor made that is not 0 (boostSound is one of boostSounds, so it is not deleted
// again).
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

// After each truck's physics update, adjusts the timed boost, water and skid sounds. A wheel below water
// level stops the skid sound and starts the water loop. Player trucks also get wind in the air, manual boost,
// heat warnings and sounds for entering and leaving water. The exit sound can play only after the race's
// physics clock passes 0.1 seconds. Turbo can start the invulnerability sound on player trucks except the
// Crazy Monster Truck. With one view, the Tutorial list closed and no custom song selected, a player's jump
// can quiet the music after 2.2 s aloft if the truck is over 75 m above ground and not descending too steeply.
void CarSound::Update() {
    bool bigJump;
    CarBody *car;
    int underwater;
    CbWheel *wheel;
    bool single;
    int k;

    // Starting turbo before the finish asks the game to play the invulnerability sound.
    // Only player trucks have this sound and the Crazy Monster Truck skips playback.
    // A repeat stops the sound on one sound update and starts it again on the next.
    // Without another request the sound stops when turbo ends. Heat warnings and boosts loop separately.
    if (invulnerable != 0) {
        int begin = !is_magical_car && startPending;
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
            int turboOn = vehicle->IsTurboOn();
            if (!turboOn) {
                started = 0;
                invulnerable->Stop();
            }
        }
    }

    if (this->heatBeep != 0) {
        float base;
        float step;
        base = vehicle->usingBoost == 0 ? 0.75f : 0.66f;
        step = LerpRange(base, 0.05f + base, 0.0f, 1.0f, vehicle->engineHeat) - heatBeepVolume;
        step = Clamp(step, -0.1f, 0.1f);
        heatBeepVolume += step;
        if (heatBeepVolume > 0.01f) {
            this->heatBeep->SetVolume(heatBeepVolume);
            this->heatBeep->PlayLoop();
        } else {
            this->heatBeep->Stop();
        }
    }

    if (boostSound != 0) {
        int hit = vehicle->IsBoosting();
        if (hit) {
            boostLoopVolume = 1.0f;
        } else {
            float f = boostLoopVolume - 4.0f * kFrameTime;
            boostLoopVolume = MaxF(0.0f, f);
        }
        if (hit || boostLoopVolume > 0.001f) {
            if (!boostSound->playing) {
                int i;
                for (i = 0; i < boostSoundCount; i++) {
                    boostSounds[i]->Stop();
                }
                boostSound = boostSounds[RandomInt(6, boostSoundCount)];
            }
            boostSound->SetVolume(boostLoopVolume);
            boostSound->SetPitch(1.0f);
            boostSound->PlayLoop();
        } else {
            boostSound->Stop();
        }
    }

    if (manualBoost != 0) {
        int enabled = vehicle->usingBoost;
        speedAlpha = 1.0f;
        if (enabled) {
            float x = vehicle->engineHeat;
            float level;
            manualBoost->PlayLoop();
            level = 0.75f + 0.75f * Sq(x);
            manualBoost->SetVolume(speedAlpha);
            manualBoost->SetPitch(level);
        } else {
            manualBoost->Stop();
        }
    }

    // Wind gets louder above 40 mph after a quarter second in the air.
    // A jump can lower the music with one view, the Tutorial list closed and no custom track selected.
    // The truck must be over 75 metres above ground and airborne for more than 1.35 seconds.
    // It must be climbing, flying level or descending at less than 30 percent of its total speed.
    // The game counts any speed below 0.01 metres per second as 0.01 when comparing descent with speed.
    // While those conditions hold, the music volume target falls from full at 2.2 seconds aloft to
    // one fifth at 3 seconds. Less than a quarter second of airtime restores the full target.
    // The overheat sound fades over the last half second of overheating.
    if (airSound != 0) {
        float air_time;
        float ground;
        float mag;
        float inv;
        air_time = vehicle->airTime;
        if (air_time > 0.25f) {
            float a = LerpRange(Mph(40.0f), Mph(100.0f), 0.0f, 1.0f, vehicle->speed);
            float b = LerpRange(0.25f, 3.0f, 0.0f, 1.0f, air_time);
            airSound->SetVolume(b * a);
            airSound->PlayLoop();
        } else {
            airSound->Stop();
        }
        ground = GetGroundHeightKeepHint(vehicle->hint, vehicle->mtx.pos.x, vehicle->mtx.pos.z);
        ValVec3 dir = vehicle->vel;
        mag = PSVECMag(&dir);
        mag = MaxF(mag, 0.01f);
        inv = 1.0f / mag;
        ScaleVector(&dir, dir, inv);
        single = GetPhysViewCount() == 1;
        bigJump = !IsChalListOpen() && single && vehicle->mtx.pos.y - ground > 75.0f && air_time > 1.35f &&
            dir.y > -0.3f && (!HasTrackMusic() || HasNoTrackMusic());
        if (bigJump) {
            SetRaceMusicFadeTarget(LerpRange(2.2f, 3.0f, 1.0f, 0.2f, air_time));
        } else if (air_time < 0.25f) {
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

    // Wheel water check, splash/water-drive loops, and sideways dirt-skid loop.
    underwater = 0;
    wheel = vehicle->wheels;
    for (k = 0; k < 4; k++) {
        ValVec3 world_point;
        car = vehicle;
        const ValVec3 *in = &wheel->local;
        MulVecM(&world_point, in, &car->mtx.rot);
        AddVec3(&world_point, world_point, car->mtx.pos);
        if (world_point.y < GetWaterHeight()) {
            underwater = 1;
            break;
        }
        wheel++;
    }

    if (waterDrive != 0 && HasWater()) {
        if (underwater) {
            float splashSpeedScale = Mph(1.0f);
            float speed = vehicle->speed;
            float s = splashSpeedScale * speed;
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

    // An undamaged truck needs at least two wheels down, none below water and speed above
    // 5 metres per second. Sideways speed must exceed 35 percent of speed to start the skid
    // sound and 15 percent to keep it going. Losing any condition resets the fade.
    if (dirtSkid != 0) {
        int shown = 0;
        float spd;
        car = vehicle;
        spd = car->speed;
        if (FAbs(car->damage) <= FLT_EPSILON && spd > 5.0f && car->groundedWheels > 1 &&
            !underwater) {
            float dot = FAbs(PSVECDotProduct(&car->vel, &car->mtx.rot.x));
            float lim = spd * (FAbs(driftTime) <= FLT_EPSILON ? 0.35f : 0.15f);
            shown = dot > lim;
            if (shown) {
                float t = Clamp(5.0f * (dot / lim - 1.0f), 0.0f, 1.0f);
                float fade = 3.0f * driftTime;
                fade = MinF(fade, 1.0f);
                dirtSkid->SetVolume(0.4f * (t * fade));
                dirtSkid->PlayLoop();
                driftTime += kFrameTime;
            }
        }
        if (!shown) {
            dirtSkid->Stop();
            driftTime = 0.0f;
        }
    }
}



// Applies the current route (SOUND_ROUTE_MIX while IsReplayScreenActive is set, otherwise SOUND_ROUTE_PLAYER) to the
// three optional parts.
void CarSound::Reset() {
    int owner = vehicle->index;
    int busy = IsReplayScreenActive();
    int mode = SOUND_ROUTE_PLAYER;
    if (busy) mode = SOUND_ROUTE_MIX;
    if (heatBeep != 0)
        heatBeep->RouteToPlayer(owner, mode);
    if (overheat != 0)
        overheat->RouteToPlayer(owner, mode);
    if (overheatStart != 0)
        overheatStart->RouteToPlayer(owner, mode);
}

// Requests one playback of the dashboard overheat start sound if present.
void CarSound::PlayOverheatStart() {
    if (overheatStart != 0) {
        overheatStart->Play();
    }
}

// Unused: would play the player truck's water bounce sound once.
void CarSound::PlayWaterBounce() {
    if (waterBounce != 0) {
        waterBounce->Play();
    }
}

// If backfire is present, sets its volume to 1.0f and requests playback.
void CarSound::PlayBackfire() {
    if (backfire != 0) {
        backfire->SetVolume(1.0f);
        backfire->Play();
    }
}
// If land is present, sets volume with LerpRange(5.0f, 20.0f, 0.2f, 0.8f, sink) and requests playback.
void CarSound::Land(float sink) {
    if (land != 0) {
        land->SetVolume(LerpRange(5.0f, 20.0f, 0.2f, 0.8f, sink));
        land->Play();
    }
}

// Requests one playback of the nice landing sound when available.
void CarSound::PlayNiceLand() {
    if (niceLand != 0) {
        niceLand->Play();
    }
}

// Runs but does nothing: the US game has no badland.sfx to play.
void CarSound::PlayBadLand() {
    if (badLand != 0) {
        badLand->Play();
    }
}
// Requests one playback of the turbo tap sound if available when jump boost starts.
void CarSound::PlayTurboTap() {
    if (turboTap != 0) {
        turboTap->Play();
    }
}
// Requests a single water sink dashboard sound if present.
void CarSound::PlayWaterSink() {
    if (waterSink != 0) {
        waterSink->Play();
    }
}
// Empty virtual sound method with no caller in this build.
void CarSound::vf34() {

}

// Queues the sound. For a non-magical car, Update can stop a prior play first and clears the request on Play.
void CarSound::QueueInvulnerableSound() {
    startPending = 1;
}
