#ifndef GAME_SOUND_H
#define GAME_SOUND_H
// A device sound: one voice a Mixer creates (mixer.cpp's NullSound, voicesnd's VoiceSound). sound.cpp's game
// sounds drive one through this interface. Rebind moves the voice to another sample
// (VoiceSound's "voicesnd: Can't rebind to %s"). The defaults are written here: each file that calls one gets a copy.
//
// A game sound (sound.cpp): the named, class-filtered sound the game code holds, driving a device Sound each frame
// from its pitch/volume/flags. Sound2D adds pan and depth, Sound3D a position and velocity heard from the
// listeners. The inline helpers are the game units' own requests (set a flag, the sound manager acts on it).
#include "game/common.h"

// Mixer voice interface stored in GameSound::dev. Provides playback, pause,
// pitch, volume and spatial controls.
class Sound {
public:
    // Constructs the device interface without starting playback or assigning a mixer voice.
    Sound(void) {}
    // Adds no cleanup after the device destructor has run. VoiceSound releases its own handles and streams.
    virtual ~Sound(void) {}
    // Deletes the NullSound on release. The shipped mixer uses VoiceSound's own Destroy instead.
    virtual void Destroy(void) { delete this; }
    virtual int IsValid(void) = 0;
    // NullSound returns failure, so collision playback skips Play and slot advance. The shipped mixer uses VoiceSound.
    virtual int Rebind(const char* name) { return 0; }
    virtual void Play(void) = 0;
    virtual void PlayLooped(void) = 0;
    virtual void Stop(void) = 0;
    virtual int State(void) = 0;
    virtual void Pause(void) = 0;
    virtual void Resume(void) = 0;
    virtual void SetPitch(f32 v) = 0;
    virtual void SetVolume(f32 v) = 0;
    virtual int Has3D(void) = 0;
    virtual void SetPan(f32 v) = 0;
    virtual void SetDepth(f32 v) = 0;
    // NullSound ignores parameter 0. The shipped VoiceSound stores it and the preview setter is unused.
    virtual void SetParam0(f32 v) {}
    // Ignores the initial zero for parameter 1 on NullSound. The shipped VoiceSound stores it.
    virtual void SetParam1(f32 v) {}
    // Ignores the initial zero for parameter 2 on NullSound. The shipped VoiceSound stores it.
    virtual void SetParam2(f32 v) {}
    // NullSound ignores the remote mask. With the shipped mixer, GameSound passes it to VoiceSound for storage.
    virtual void SetRemotes(u32 mask) {}
    virtual void Set3D(const ValVec3* vel, const ValVec3* pos) = 0;
    virtual void vf58(void) = 0;
    virtual void Event(s32* ev) = 0;
    // Returns zero for NullSound despite its timeout. The shipped mixer reads the length from VoiceSound.
    virtual f32 GetLength(void) { return 0.0f; }
};

struct Listener;

// SoundManager groups sounds by class. Each stores a device pointer, volume,
// pitch, routing mask and playback flags.
class GameSound {
public:
    GameSound(const char* name, int cls);
    virtual ~GameSound(void);
    virtual void Update(Listener* listeners, int n);
    virtual void Apply(Listener* l, int n);
    // Leaves the volume cull result intact for ordinary 2D sounds without testing the listeners.
    virtual void PreUpdate(const Listener* l, int n) {}

    void Cull(Listener* listeners, int n);
    void Step(Listener* listeners, int n);
    void RouteToPlayer(s32 id, int on);  // on: a SoundRoute (below)

    // Requests a single play by setting start and clearing loop and stop.
    void Play(void) {
        start = 1;
        loop = 0;
        stop = 0;
    }
    // Requests looping playback by clearing stop and setting loop and start.
    void PlayLoop(void) {
        stop = 0;
        loop = 1;
        start = 1;
    }
    // Requests a stop and cancels any restart request, leaving start and loop unchanged.
    void Stop(void) {
        stop = 1;
        restart = 0;
    }
    // Requests a restart by setting restart and clearing stop. A new play still needs start.
    void Restart(void) {
        restart = 1;
        stop = 0;
    }
    // Stores a new volume and sets volumeDirty only when the volume changes.
    void SetVolume(f32 v) {
        if (v != volume) {
            volumeDirty = 1;
            volume = v;
        }
    }
    // Stores a new pitch and sets pitchDirty only when the pitch changes.
    void SetPitch(f32 v) {
        if (v != pitch) {
            pitchDirty = 1;
            pitch = v;
        }
    }
    // Stores the Wii Remote mask and flags it for the next sound update, even when it has not changed.
    void SetMask(u32 m) {
        mask = m;
        maskDirty = 1;
    }
    int Playing(void) { return playing; }
    int GetClass(void) const { return cls; }
    // Sets device parameter 0 (sent through Sound::SetParam0 by Apply).
    void SetParam0(f32 v) {
        paramDirty[0] = 1;
        param[0] = v;
    }

    // Starts at 1. 2D sends it directly. Playing, audible 3D sound scales it by the weighted Doppler factor.
    f32 pitch;        // offset 0x4
    // Cull requires volume above 0.05 for playing sounds outside class 0. The distance gain calculation caps it at 1.
    f32 volume;       // offset 0x8
    // Create2D or Create3D supplies the device sound. A null result leaves the length at zero.
    Sound* dev;       // offset 0xC
    // Dash sounds match this ID to a listener. Engine and squeal sorting favors the car targeted by camera zero.
    s32 player;       // offset 0x10
    // Remote speaker mask. Dash routing uses 1 << slot for the first player match, or zero if off or unmatched.
    u32 mask;         // offset 0x14
    // Cull starts with playing sounds above volume 0.05 or playing class 0 sounds. PreUpdate can still clear this flag.
    u8 active;        // offset 0x18
    // Step can leave this set while paused. It clears it in state 3 when it does not start playback.
    u8 playing;       // offset 0x19
    // Set to 1 for both 2D and 3D sounds and never read. Pitch and volume each have their own initial value.
    f32 unk1C;        // offset 0x1C
    // An unused zero in each sound. The duration and the three event parameters are initialized separately.
    f32 unk20;        // offset 0x20
    // Unread duration cached by both 2D and 3D constructors. Zero without a device.
    f32 length;       // offset 0x24
    // Three values start at zero. Only slot 0 has a GameSound setter. Neither device applies them to the audio.
    f32 param[3];     // offset 0x28
    // One flag per device parameter. All three start set and Apply clears each flag before sending its value.
    u8 paramDirty[3]; // offset 0x34
    // Name of up to 12 bytes. A leak passes it to silent DebugPrint. A failed removal passes it to GamePanic.
    char name[0xD];   // offset 0x37
    // SoundClass value, 0 to 8. Class 0 (UI) skips the 0.05 volume cull and the DbgFlag(0x200) start test.
    s32 cls;          // offset 0x44
    // Set when inactive or out of class voices. Step skips Update while paused. A playing voice honors stop first.
    u8 paused;        // offset 0x48
    // Pending play request. Device state 3 consumes it only when debug flag 0x200 is clear or the class is zero.
    u8 start;         // offset 0x49
    // Stop request for Step. Starts set. Play, PlayLoop and Restart clear it. Stop sets it.
    u8 stop;          // offset 0x4A
    // Step starts looped if 1: PlayLoop, ringchal, trackobj set it; Play, ringchal, stunts, zone and the ctor clear it.
    u8 loop;          // offset 0x4B
    // Restart request. In device state 1, Step clears it and stops the device if neither stop nor pause takes priority.
    u8 restart;       // offset 0x4C
    // The base update clears this flag and sends volume. Audible 3D sounds bypass it and send calculated gain.
    u8 volumeDirty;   // offset 0x4D
    // Queues initial and changed pitch for 2D updates. The 3D Doppler calculation bypasses this flag.
    u8 pitchDirty;    // offset 0x4E
    // Starts set. Every SetMask queues a remote mask write, even for the same mask. The 2D update consumes it.
    u8 maskDirty;     // offset 0x4F
    // Stays zero. A nonzero value would be passed by address and cleared. Both device Event methods are empty.
    s32 event;        // offset 0x50
};

// Spatial GameSound used by action sequences and collision audio. References
// the source position and velocity and stores radius, gain and audibility.
class Sound3D : public GameSound {
public:
    Sound3D(const char* name, int cls, ValVec3* vel, ValVec3* pos);
    // Leaves position and velocity alone. GameSound removes the sound and releases its device only if one exists.
    virtual ~Sound3D(void) {}
    virtual void Update(Listener* listeners, int n);
    virtual void PreUpdate(const Listener* listeners, int n);
    f32 Radius(void) const { return radius; }
    static void* operator new(size_t size, const char* tag);
    static void operator delete(void* p);

    u8 pad54[0x10];
    // PreUpdate clears it. An active sound needs a listener closer than 200 + radius to become audible and stay active.
    u8 audible;     // offset 0x64
    // Largest attenuated listener volume, starting at zero. Devices without 3D support receive this as volume.
    f32 gain;       // offset 0x68
    // Near distance for attenuation. A listener must be strictly closer than this plus 200 to contribute.
    f32 radius;     // offset 0x6C
    // Borrowed source velocity for listener-relative Doppler. Neither device takes the native Set3D path.
    ValVec3* vel;   // offset 0x70
    // Live position for culling and software pan, depth and Doppler. Neither device accepts a direct 3D position.
    ValVec3* pos;   // offset 0x74
};

// GameSound with pan and depth controls. The music player creates these
// voices in its track buffers.
class Sound2D : public GameSound {
public:
    Sound2D(const char* name, int cls);
    // Adds no cleanup for pan or depth. GameSound removes the sound from the manager only if it has a device.
    virtual ~Sound2D(void) {}
    virtual void Update(Listener* listeners, int n);

    // Updates pan and sets panDirty only when the new pan differs.
    void SetPan(f32 v) {
        if (v != pan) {
            panDirty = 1;
            pan = v;
        }
    }
    // Updates depth and sets depthDirty only when the new depth differs.
    void SetDepth(f32 v) {
        if (v != depth) {
            depthDirty = 1;
            depth = v;
        }
    }

    u8 pad54[0x10];
    // Starts centered. Two-player engine loops request -1 or 1, and only a dirty pan is sent to the device.
    f32 pan;        // offset 0x64
    // Initial depth 1 is pending on creation. A player car's engine loops request zero before their first update.
    f32 depth;      // offset 0x68
    // Forces an initial pan write after the base update. Later SetPan calls queue a write only on change.
    u8 panDirty;    // offset 0x6C
    // Set initially and on a depth change. The 2D update clears it and writes depth after checking pan.
    u8 depthDirty;  // offset 0x6D
};

// Player-specific 2D sound. PreUpdate keeps it active only if a listener ID matches the player.
class SoundDash : public Sound2D {
public:
    SoundDash(const char* name, int cls, s32 player, int on);
    virtual void Update(Listener* listeners, int n);
    virtual void PreUpdate(const Listener* listeners, int n);

    // On a cull pass that reaches PreUpdate, records any listener matching this player. A miss clears active.
    bool heard;  // offset 0x6E
};

// GameSound::cls, named by GetSoundClassName (sound.cpp). kSndClassCount is the number of classes.
enum SoundClass {
    kSndClassUi = 0,
    kSndClassCountdown = 1,
    kSndClassEngine2D = 2,
    kSndClassEngine = 3,
    kSndClassTireSqueal = 4,
    kSndClassCrash = 5,
    kSndClassEngineStart = 6,
    kSndClassGearChange = 7,
    kSndClassWind = 8,
    kSndClassCount = 9
};

int InitializeSoundManager(void);
void ShutdownSound(void);
int IsSoundActive(void);
void SetPrimaryOnlyFlag(void);
void ClearSoundPrimaryOnly(void);
void SetSoundPlayerCount(s32 n);
void SetSoundPlayerId(int i, s32 id);
void LoadSoundPackage(const char* package);
void ReleaseSoundSamples(void);
void SetSoundListenerCount(s32 n);
const char* GetSoundClassName(int cls);
SoundDash* CreateSoundDash(const char* name, int cls, s32 player, int on);
Sound3D* Create3DSound(const char* name, int cls, ValVec3* vel, ValVec3* pos);
Sound2D* CreateSound2D(const char* name, int cls);
Sound2D* CreateSound2DInPlace(const char* name, int cls, void* mem, int );
void DestroyGameSound(GameSound* sound);
void LogSoundGrabFailure(const char* name);
// Where a car's sound plays: shared mix (0) or routed to that player's own output (2); sound.cpp tests it as a flag.
enum SoundRoute { SOUND_ROUTE_MIX = 0, SOUND_ROUTE_PLAYER = 2 };
void LoadSoundSamples(const char* name);

#endif
