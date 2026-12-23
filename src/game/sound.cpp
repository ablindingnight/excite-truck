// Sounds (0x802062E8-0x80207960): starting and stopping the sound system, the game sound classes
// (2D, 3D with distance, panning and doppler from the listeners, and the "dash" sounds heard only by
// one player) and their state machine against the device sound, plus defaults of the Mixer and Sound
// interfaces. Names are guesses apart from the class names, pool and messages.
// Classes: Sound2D, Sound3D, SoundDash.
// Talks to: soundmgr, mixer, voicesnd, musicplr; used by every sound-making system.
#include "game/musicplr.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/dbgflag.h"
#include "game/moduletag.h"
#include "game/soundmgr.h"
#include "game/mixer.h"
#include "game/sound.h"
#include "game/pool.h"
#include <revolution/MTX/vec.h>

extern "C" {
   // music init
   // music shutdown
}

#include "game/listener.h"
#include "game/mathutil.h"
#include "game/vec3_inl.h"

class GameSound;

extern "C" {
}

class GameSound;

SoundManager* gSoundManagerPtr;  // sound manager
u8 gNoSoundDevices;
s32 gSoundPlayerCount;            // players
s32 gSoundPlayerIds[4];         // player ids
s32 gSound3DPoolUsers;            // live 3D sounds
Pool* gSound3DPool;          // 3D sound pool
s32 gSoundGrabFailures;            // failed grabs

extern "C" {

// Starts the mixer and the sound manager; returns 0 and shuts the mixer down again if
// the manager did not come up enabled.
int InitializeSoundManager(void) {
    InitializeAudioMixer(gNoSoundDevices == 0);
    DebugPrint("using sound mixer %s", GetMixerByIndex(GetCurrentMixerIndex())->Name());
    gSoundManagerPtr = new ("SoundManager") SoundManager(GetMixerByIndex(GetCurrentMixerIndex()));
    if (gSoundManagerPtr) {
        if (gSoundManagerPtr->enabled) {
            InitializeMusicBuffer();
            return 1;
        }
        delete gSoundManagerPtr;
        gSoundManagerPtr = NULL;
    }
    ShutdownMixer(gNoSoundDevices == 0);
    return 0;
}

void ShutdownSound(void) {
    ShutdownMusicPlayer();
    delete gSoundManagerPtr;
    gSoundManagerPtr = NULL;
    ShutdownMixer(gNoSoundDevices == 0);
}

int IsSoundActive(void) { return gSoundManagerPtr != NULL; }

void SetPrimaryOnlyFlag(void) { gSoundManagerPtr->primaryOnly = 1; }

void ClearSoundPrimaryOnly(void) { gSoundManagerPtr->primaryOnly = 0; }

void SetSoundPlayerCount(s32 n) { gSoundPlayerCount = n; }

void SetSoundPlayerId(int i, s32 id) { gSoundPlayerIds[i] = id; }

}  // extern "C"

void Mixer::vf3C(void) {}

extern "C" void LoadSoundSamples(const char* name) { GetMixerByIndex(GetCurrentMixerIndex())->LoadSamples(name); }

void Mixer::CacheSample(const char* package, const char* sample) {}

extern "C" void LoadSoundPackage(const char* package) { GetMixerByIndex(GetCurrentMixerIndex())->LoadPackage(package); }

extern "C" void ReleaseSoundSamples(void) { GetMixerByIndex(GetCurrentMixerIndex())->ReleaseSamples(); }

extern "C" {

void SetSoundListenerCount(s32 n) { gSoundManagerPtr->SetListenerCount(n); }

void SetSoundListener(const Listener& listener, int i) { gSoundManagerPtr->SetListener(listener, i); }

// The SNDCLASS_ name of a sound class (0 to 9).
const char* GetSoundClassName(int cls) {
    const char* names[10] = {
        "SNDCLASS_UI",           "SNDCLASS_COUNTDOWN",  "SNDCLASS_ENGINE_2D", "SNDCLASS_ENGINE",
        "SNDCLASS_TIRESQUEAL",   "SNDCLASS_CRASH",      "SNDCLASS_ENGINE_START",
        "SNDCLASS_GEARCHANGE",   "SNDCLASS_WIND",       "SNDCLASS_COUNT",
    };
    if (cls < 10) {
        return names[cls];
    }
    return "<invalid>";
}

}  // extern "C"

GameSound::GameSound(const char* name, int cls) {
    strncpy(this->name, name, 0xC);
    this->name[0xC] = 0;
    dev = NULL;
    this->cls = cls;
    pitch = 1.0f;
    volume = 1.0f;
    start = 0;
    paused = 0;
    stop = 1;
    restart = 0;
    loop = 0;
    pitchDirty = 1;
    volumeDirty = 1;
    maskDirty = 1;
    player = -100;
    mask = 0;
    active = 0;
    playing = 0;
    unk20 = 0.0f;
    unk1C = 1.0f;
    length = 0.0f;
    event = 0;
    for (int i = 0; i < 3; i++) {
        param[i] = 0.0f;
        paramDirty[i] = 1;
    }
}

GameSound::~GameSound(void) {
    if (dev) {
        gSoundManagerPtr->Remove(this);
        gSoundManagerPtr->ReleaseSound(dev);
        dev = NULL;
    }
}

// Sets the sound's mask to 1 << the player's index (sent with SetRemotes); an unknown player or off clears the mask.
extern "C" void RouteSoundToPlayer(GameSound* sound, s32 player, int on) {
    int idx = -1;
    for (int i = 0; i < gSoundPlayerCount; i++) {
        if (player == gSoundPlayerIds[i]) {
            idx = i;
            break;
        }
    }
    if (idx >= 0 && on) {
        sound->maskDirty = 1;
        sound->mask = 1 << idx;
    } else {
        sound->SetMask(0);
    }
}

// A playing sound is active if its volume is above 0.05 (class 0 is always); an active sound then runs its PreUpdate.
extern "C" void UpdateSoundActive(GameSound* sound, Listener* listeners, int n) {
    int music = sound->cls == 0;
    int on = sound->playing && (sound->volume > 0.05f || music);
    sound->active = on;
    if (on) {
        sound->PreUpdate(listeners, n);
    }
}

/* Helper name unproven */

// Brings the device sound in step with the requested state (stop, pause, restart, start, resume) by the device state
// it reports, passes on any event, and updates the sound unless paused.
extern "C" void UpdateGameSound(GameSound* sound, Listener* listeners, int n) {
    int state = sound->dev->State();
    sound->playing = 1;
    switch (state) {
    case 1:
        if (sound->stop) {
            sound->dev->Stop();
        } else if (sound->paused) {
            sound->dev->Pause();
        } else if (sound->restart) {
            sound->restart = 0;
            sound->dev->Stop();
        }
        break;
    case 3:
        if (sound->start && (!DbgFlag(0x200) || sound->cls == 0)) {
            sound->start = 0;
            if (sound->loop) {
                sound->dev->PlayLooped();
            } else {
                sound->dev->Play();
            }
        } else {
            sound->playing = 0;
        }
        if (sound->paused) {
            sound->dev->Pause();
        }
        break;
    case 2:
        if (!sound->paused) {
            if (sound->stop) {
                sound->dev->Stop();
            } else {
                sound->dev->Resume();
            }
        }
        break;
    }
    if (sound->event) {
        sound->dev->Event(&sound->event);
        sound->event = 0;
    }
    if (!sound->paused) {
        sound->Update(listeners, n);
    }
}

void GameSound::Apply(Listener* l, int n) {
    if (paramDirty[0]) {
        paramDirty[0] = 0;
        dev->SetParam0(param[0]);
    }
    if (paramDirty[1]) {
        paramDirty[1] = 0;
        dev->SetParam1(param[1]);
    }
    if (paramDirty[2]) {
        paramDirty[2] = 0;
        dev->SetParam2(param[2]);
    }
}

// Sends only the changed volume, pitch and mask to the device sound, then the parameters.
void GameSound::Update(Listener* listeners, int n) {
    if (volumeDirty) {
        volumeDirty = 0;
        dev->SetVolume(volume);
    }
    if (pitchDirty) {
        pitchDirty = 0;
        dev->SetPitch(pitch);
    }
    if (maskDirty) {
        maskDirty = 0;
        dev->SetRemotes(mask);
    }
    Apply(listeners, n);
}

void* Sound3D::operator new(size_t size, const char* tag) {
    if (gSound3DPoolUsers == 0) {
        gSound3DPool = new ("Sound3D::pool") Pool("Sound3D::pool", 0xC0, sizeof(Sound3D));
    }
    void* p = gSound3DPool->Alloc();
    if (p) {
        gSound3DPoolUsers++;
    }
    return p;
}

void Sound3D::operator delete(void* p) {
    gSound3DPool->Free(p);
    if (--gSound3DPoolUsers == 0) {
        delete gSound3DPool;
        gSound3DPool = NULL;
    }
}

// Distance gain: 1 within radius, else radius divided by the distance (the distance is reduced by 0.75
// of the z offset when z is positive).
static f32 Attenuation(const ValVec3* listener_offset, f32 radius) {
    f32 dist = PSVECMag(listener_offset) - MaxF(0.0f, 0.75f * listener_offset->z);
    return radius / MaxF(dist, radius);
}

// A sound is audible if any listener is within 200 plus its radius; its gain is the best
// attenuated volume over the listeners.
void Sound3D::PreUpdate(const Listener* listeners, int n) {
    audible = 0;
    gain = 0.0f;
    if (active) {
        for (int i = 0; i < n; i++) {
            const ValMatrix* m = listeners[i].mtx;
            ValVec3 d;
            InverseTransformPoint(&d, *pos, m);
            if (PSVECDotProduct(&d, &d) < (200.0f + radius) * (200.0f + radius)) {
                audible = 1;
                gain = MaxF(gain, MinF(volume, 1.0f) * Attenuation(&d, Radius()));
            }
        }
        if (!audible) {
            active = 0;
        }
    }
}

// With a device that does 3D it passes the velocity and position on. Otherwise it sets the gain and, from the
// listeners mixed with weight 1 / distance, the pan, depth and a doppler pitch (using the constant 339.97).
void Sound3D::Update(Listener* listeners, int n) {
    int i;
    if (audible) {
        if (dev->Has3D()) {
            GameSound::Update(listeners, n);
            dev->Set3D(vel, pos);
        } else {
            Apply(listeners, n);
            dev->SetVolume(gain);
            if (playing) {
                f32 wsum = 0.0f;
                f32 pan = 0.0f;
                f32 depth = 0.0f;
                f32 doppler = 0.0f;
                for (i = 0; i < n; listeners++, i++) {
                    ValVec3 listener_position = listeners->mtx->pos;
                    ValVec3 listener_velocity = *listeners->vel;
                    ValVec3 d;
                    SubtractVec3(&d, *pos, listener_position);
                    f32 dist = PSVECMag(&d);
                    if (dist > 0.1f) {
                        f32 w = 1.0f / dist;
                        const ValVec3* right = &listeners->mtx->rot.x;
                        ScaleVector(&d, d, w);
                        wsum += w;
                        f32 p = PSVECDotProduct(&d, right);
                        if (dist < 1.5f) {
                            p *= dist / 1.5f;
                        }
                        pan += p * w;
                        f32 q = PSVECDotProduct(&d, &listeners->mtx->rot.z);
                        if (dist < 1.5f) {
                            q = 1.0f + (dist / 1.5f) * (q - 1.0f);
                        }
                        depth += q * w;
                        ValVec3 rv;
                        SubtractVec3(&rv, *vel, listener_velocity);
                        f32 r = 339.97f / (339.97f + PSVECDotProduct(&rv, &d));
                        doppler += r * w;
                    }
                }
                f32 inv = 1.0f / MaxF(wsum, 0.0001f);
                dev->SetPitch(pitch * (doppler * inv));
                dev->SetPan(Clamp(pan * inv, -1.0f, 1.0f));
                dev->SetDepth(Clamp(depth * inv, -1.0f, 1.0f));
            }
        }
    }
}

Sound3D::Sound3D(const char* name, int cls, ValVec3* vel, ValVec3* pos) : GameSound(name, cls) {
    gain = 0.0f;
    radius = 4.5f;
    audible = 1;
    this->vel = vel;
    this->pos = pos;
    dev = gSoundManagerPtr->Create3(name, cls);
    if (dev) {
        gSoundManagerPtr->Add3(this);
    }
    length = dev ? dev->GetLength() : 0.0f;
}

Sound2D::Sound2D(const char* name, int cls) : GameSound(name, cls) {
    pan = 0.0f;
    panDirty = 1;
    depth = 1.0f;
    depthDirty = 1;
    dev = gSoundManagerPtr->Create2(name, cls);
    if (dev) {
        gSoundManagerPtr->Add2(this);
    }
    length = dev ? dev->GetLength() : 0.0f;
}

void Sound2D::Update(Listener* listeners, int n) {
    GameSound::Update(listeners, n);
    if (panDirty) {
        panDirty = 0;
        dev->SetPan(pan);
    }
    if (depthDirty) {
        depthDirty = 0;
        dev->SetDepth(depth);
    }
}

SoundDash::SoundDash(const char* name, int cls, s32 player, int on) : Sound2D(name, cls) {
    this->player = player;
    RouteSoundToPlayer(this, player, on);
}

// Stays active only if one of the listeners is the player it belongs to.
void SoundDash::PreUpdate(const Listener* listeners, int n) {
    heard = false;
    for (int i = 0; i < n; i++) {
        heard |= listeners[i].id == player;
    }
    active = (active & heard) != 0;
}

void SoundDash::Update(Listener* listeners, int n) { Sound2D::Update(listeners, n); }

extern "C" {

SoundDash* CreateSoundDash(const char* name, int cls, s32 player, int on) {
    SoundDash* sound = new ("SoundDash") SoundDash(name, cls, player, on);
    if (sound && !sound->dev) {
        delete sound;
        return NULL;
    }
    return sound;
}

// Makes a 3D sound; returns NULL if the device sound could not be made.
Sound3D* Create3DSound(const char* name, int cls, ValVec3* vel, ValVec3* pos) {
    Sound3D* s = new ("Sound3D") Sound3D(name, cls, vel, pos);
    if (s && !s->dev) {
        delete s;
        return NULL;
    }
    return s;
}

Sound2D* CreateSound2D(const char* name, int cls) {
    Sound2D* s = new ("Sound") Sound2D(name, cls);
    if (s && !s->dev) {
        delete s;
        return NULL;
    }
    return s;
}

}  // extern "C"

extern "C" {

Sound2D* CreateSound2DInPlace(const char* name, int cls, void* mem, int) {
    Sound2D* s = new (mem) Sound2D(name, cls);
    if (s->dev) {
        return s;
    }
    return NULL;
}

void DestroyGameSound(GameSound* sound) { sound->~GameSound(); }

void LogSoundGrabFailure(const char* name) { DebugPrint("sound: %08d: grab failed (%s)", ++gSoundGrabFailures, name); }

}  // extern "C"
