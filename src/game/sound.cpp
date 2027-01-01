// The game's 2D, dashboard and 3D sounds. Startup creates the mixer and sound manager, and a successful start
// also prepares the music buffers. A sound with a device joins the manager.
// Unused: shutdown would release buffers, manager and mixer in that order. The title menu loop never returns.
// Play and Stop set requests. The manager calls Cull, sorts the classes and budgets voices, then calls
// Step on every sound, even those marked for pause. Step processes requests but skips Update when paused.
// Cull requires the playing flag. Only class 0 (UI) skips the volume threshold of 0.05 and only that
// class competes for voices in primary-only mode. Sound2D sends pan and depth.
// SoundDash also needs a listener watching its car. In Versus either listener can match. This test is
// separate from the optional Wii Remote speaker mask.
// Sound3D uses the strongest gain within range. If audible and playing, it mixes pan, depth and Doppler
// pitch by inverse distance across all listeners over 0.1 units away, including those beyond that range.
// Unused: device 3D. Both sound implementations report that they lack it.
// The three allocating factories delete a sound without a device. In-place creation returns null on the same
// failure and leaves the storage with the caller.
// Talks to: soundmgr, mixer, voicesnd, musicplr, world, cammgr, phystask.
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

#include "game/listener.h"
#include "game/mathutil.h"
#include "game/vec3_inl.h"

class GameSound;

class GameSound;

SoundManager* gSoundManagerPtr;  // sound manager
u8 gNoSoundDevices;
s32 gSoundPlayerCount;            // players
s32 gSoundPlayerIds[4];         // player ids
s32 gSound3DPoolUsers;            // live 3D sounds
Pool* gSound3DPool;          // 3D sound pool
s32 gSoundGrabFailures;            // failed grabs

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

// Shuts down the music player, deletes and clears gSoundManagerPtr, and calls ShutdownMixer(gNoSoundDevices == 0).
void ShutdownSound(void) {
    ShutdownMusicPlayer();
    delete gSoundManagerPtr;
    gSoundManagerPtr = NULL;
    ShutdownMixer(gNoSoundDevices == 0);
}

// Reports whether a sound manager exists so UI playback can return before selecting a voice if it is absent.
int IsSoundActive(void) { return gSoundManagerPtr != NULL; }

// Restricts voice allocation to UI sounds until ClearSoundPrimaryOnly. Active sounds in other classes get paused.
void SetPrimaryOnlyFlag(void) { gSoundManagerPtr->primaryOnly = 1; }

// Lets active sounds from all classes compete for voices again, subject to the voice budget.
void ClearSoundPrimaryOnly(void) { gSoundManagerPtr->primaryOnly = 0; }

// Sets how many player slots sound routing searches for a car ID. World cleanup sets the count to zero.
void SetSoundPlayerCount(s32 n) { gSoundPlayerCount = n; }

// Maps a sound routing slot to a car index. Setup fills the slots with -1 before assigning player cars.
void SetSoundPlayerId(int i, s32 id) { gSoundPlayerIds[i] = id; }

// Unused: empty mixer slot with no caller.
void Mixer::vf3C(void) {}

// Asks the selected mixer to load race samples. The voice mixer reads sounds.val and loads racesnd.res.
void LoadSoundSamples(const char* name) { GetMixerByIndex(GetCurrentMixerIndex())->LoadSamples(name); }

// Unused: single-sample cache slot. The default ignores both names.
void Mixer::CacheSample(const char* package, const char* sample) {}

// Passes the track package to the mixer even when the pre-race or post-race song triggered the load.
void LoadSoundPackage(const char* package) { GetMixerByIndex(GetCurrentMixerIndex())->LoadPackage(package); }

// Asks the selected mixer to release race audio. The voice mixer clears sample entries and frees cached packages.
void ReleaseSoundSamples(void) { GetMixerByIndex(GetCurrentMixerIndex())->ReleaseSamples(); }

// Sets the number of listeners used for sound processing to the physics view count, or one at teardown.
void SetSoundListenerCount(s32 n) { gSoundManagerPtr->SetListenerCount(n); }

// Updates one listener's ID and its pointers to the camera pose and velocity.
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

// Keeps the first 12 characters of name and the class, with no device sound yet: pitch and volume 1, stopped and not
// looping, paused, restarting or playing, player -100, mask 0, params 0, and pitch, volume, mask and params dirty.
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

// With a non-null dev, removes this sound from the manager, releases dev and clears it.
GameSound::~GameSound(void) {
    if (dev) {
        gSoundManagerPtr->Remove(this);
        gSoundManagerPtr->ReleaseSound(dev);
        dev = NULL;
    }
}

// Sets the sound's mask to 1 << the player's index (sent with SetRemotes); an unknown player or off clears the mask.
void GameSound::RouteToPlayer(s32 id, int on) {
    int idx = -1;
    for (int i = 0; i < gSoundPlayerCount; i++) {
        if (id == gSoundPlayerIds[i]) {
            idx = i;
            break;
        }
    }
    if (idx >= 0 && on) {
        SetMask(1 << idx);
    } else {
        SetMask(0);
    }
}

// A playing sound passes the first test at volume above 0.05 or in class 0. PreUpdate can still reject it.
void GameSound::Cull(Listener* listeners, int n) {
    int music = cls == 0;
    int on = playing && (volume > 0.05f || music);
    active = on;
    if (on) {
        PreUpdate(listeners, n);
    }
}

// For a playing voice, stop takes priority over pause, then restart. Restart clears its flag and stops
// the voice. A stopped voice needs a start request, which debug flag 0x200 blocks outside class 0 (UI).
// A paused voice is stopped or resumed once the pause request is gone. Skip the final Update when paused.
// Unused: sending a pending event, since nothing sets one.
void GameSound::Step(Listener* listeners, int n) {
    int state = dev->State();
    playing = 1;
    switch (state) {
    case 1:
        if (stop) {
            dev->Stop();
        } else if (paused) {
            dev->Pause();
        } else if (restart) {
            restart = 0;
            dev->Stop();
        }
        break;
    case 3:
        if (start && (!DbgFlag(0x200) || cls == 0)) {
            start = 0;
            if (loop) {
                dev->PlayLooped();
            } else {
                dev->Play();
            }
        } else {
            playing = 0;
        }
        if (paused) {
            dev->Pause();
        }
        break;
    case 2:
        if (!paused) {
            if (stop) {
                dev->Stop();
            } else {
                dev->Resume();
            }
        }
        break;
    }
    if (event) {
        dev->Event(&event);
        event = 0;
    }
    if (!paused) {
        Update(listeners, n);
    }
}

// For each of the three parameters whose dirty flag is set, clears the flag and sends param[i] to the device sound
// (SetParam0, SetParam1, SetParam2).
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

// Allocates a Sound3D from gSound3DPool, making the pool (0xC0 entries) when there are no users yet and counting each
// successful allocation in gSound3DPoolUsers; tag is not used.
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

// Returns the block to the pool. When the user count reaches zero, deletes the pool and clears its pointer.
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

// Among listeners strictly inside 200 plus the radius, take the best attenuated volume, capped at 1.
// With none in range, the sound is dropped and gets no voice this update.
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

// If audible, send the gain from PreUpdate. While playing, mix direction and relative motion across
// listeners farther than 0.1 units away, even those outside the gain test. Unused: the Set3D path.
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

// Starts with gain 0.0f, radius 4.5f and audible set, keeps the vel and pos pointers, creates the device sound with
// Create3D and adds this to the sound manager when that works; length is the device's, or 0.0f without one.
Sound3D::Sound3D(const char* name, int cls, ValVec3* vel, ValVec3* pos) : GameSound(name, cls) {
    gain = 0.0f;
    radius = 4.5f;
    audible = 1;
    this->vel = vel;
    this->pos = pos;
    dev = gSoundManagerPtr->Create3D(name, cls);
    if (dev) {
        gSoundManagerPtr->Add3D(this);
    }
    length = dev ? dev->GetLength() : 0.0f;
}

// Starts with pan 0.0f and depth 1.0f (both marked changed), creates the device sound with Create2D and adds this to
// the sound manager when that works; length is the device's, or 0.0f without one.
Sound2D::Sound2D(const char* name, int cls) : GameSound(name, cls) {
    pan = 0.0f;
    panDirty = 1;
    depth = 1.0f;
    depthDirty = 1;
    dev = gSoundManagerPtr->Create2D(name, cls);
    if (dev) {
        gSoundManagerPtr->Add2D(this);
    }
    length = dev ? dev->GetLength() : 0.0f;
}

// Runs GameSound::Update, then sends pan and depth to the device sound if they changed.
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

// Stores the player ID and sets its first matching mask bit if on is nonzero. Otherwise the mask is zero.
SoundDash::SoundDash(const char* name, int cls, s32 player, int on) : Sound2D(name, cls) {
    this->player = player;
    RouteToPlayer(player, on);
}

// Keep the sound active if at least one listener targets this car. This does not select an output speaker.
void SoundDash::PreUpdate(const Listener* listeners, int n) {
    heard = false;
    for (int i = 0; i < n; i++) {
        heard |= listeners[i].id == player;
    }
    active = (active & heard) != 0;
}

// Applies the normal 2D sound update after the separate listener check for the player's car.
void SoundDash::Update(Listener* listeners, int n) { Sound2D::Update(listeners, n); }

// Creates a SoundDash. If it has no device sound, the factory deletes it and returns null.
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

// Creates a Sound2D. If it has no device sound, the factory deletes it and returns null.
Sound2D* CreateSound2D(const char* name, int cls) {
    Sound2D* s = new ("Sound") Sound2D(name, cls);
    if (s && !s->dev) {
        delete s;
        return NULL;
    }
    return s;
}

// Constructs a Sound2D in place and returns NULL if it has no device.
Sound2D* CreateSound2DInPlace(const char* name, int cls, void* mem, int) {
    Sound2D* s = new (mem) Sound2D(name, cls);
    if (s->dev) {
        return s;
    }
    return NULL;
}

// Runs the destructor for a music voice built in place, leaving its storage in the track buffer.
void DestroyGameSound(GameSound* sound) { sound->~GameSound(); }

// Counts failures to allocate the first sample voice. The debug print produces no output.
void LogSoundGrabFailure(const char* name) { DebugPrint("sound: %08d: grab failed (%s)", ++gSoundGrabFailures, name); }
