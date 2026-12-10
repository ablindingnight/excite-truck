// Mixer (0x80208A18-0x80209448): the list of sound devices ("mixers"), the effects volume setting and
// the volume handles that scale it, plus the null mixer and its null sounds used when there is no
// sound device. Names are guesses apart from the keys and messages.
// Also the quality setting; the NullMixer is registered beside the real VoiceSoundMixer.
// Talks to: voicesnd (real mixer), options, ident; used by soundmgr.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/mixer.h"
#include "game/locstring.h"
#include "macros.h"
#include "game/identevent.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
int strncmp(const char* a, const char* b, size_t n);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
s32 GetMilliseconds(void);                   // milliseconds
int GetConsoleSoundMode(void);                   // sound mode
void GetOrSetOptionFloat(int owner, const char* key, f32* value);
void SetOptionFloatValue(int owner, const char* key, f32 value);
void SyncOptionInt(int owner, const char* key, s32* value);
void SetOptionInt(int owner, const char* key, s32 value);
int RegisterOptionCallback(const char* name, void (*cb)(void));
void RemoveOptionCallback(int handle, void (*cb)(void));
void CreateVoiceSoundMixer(void);
}

void IdentRegisterCallback(void (*cb)(int, int));
void* operator new(size_t size, const char* tag);

class LocString;
extern "C" {
}

class Sound {
public:
    Sound(void) {}
    virtual ~Sound(void) {}
    virtual void Destroy(void) { delete this; }
    virtual int IsValid(void) = 0;
    virtual int Rebind(void) { return 0; }
    virtual void Play(void) = 0;
    virtual void PlayLooped(void) = 0;
    virtual void Stop(void) = 0;
    virtual int State(void) = 0;
    virtual void Pause(void) = 0;
    virtual void Resume(void) = 0;
    virtual void SetPitch(void) = 0;
    virtual void SetVolume(void) = 0;
    virtual int Has3D(void) = 0;
    virtual void SetPan(void) = 0;
    virtual void SetDepth(void) = 0;
    virtual void vf44(f32 v) {}
    virtual void vf48(f32 v) {}
    virtual void vf4C(f32 v) {}
    virtual void SetRemotes(u32 mask) {}
    virtual void Set3D(void) = 0;
    virtual void vf58(void) = 0;
    virtual void Event(void) = 0;
    virtual f32 GetLength(void) { return 0.0f; }
};

// A sound that only keeps its state.
class NullSound : public Sound {
public:
    NullSound(void) { state = 3; }
    virtual ~NullSound(void) {}
    virtual int IsValid(void) { return 1; }
    virtual void Play(void) {
        start = GetMilliseconds();
        state = 1;
    }
    virtual void PlayLooped(void) {
        start = GetMilliseconds();
        state = 1;
    }
    virtual void Stop(void) { state = 3; }
    virtual void Pause(void) { state = 2; }
    virtual void Resume(void) { state = 1; }
    virtual int State(void) {
        if (start + 2000 < GetMilliseconds()) {
            state = 3;
        }
        return state;
    }
    virtual void SetPitch(void) {}
    virtual void SetPan(void) {}
    virtual void SetDepth(void) {}
    virtual void SetVolume(void) {}
    virtual int Has3D(void) { return 0; }
    virtual void Set3D(void) {}
    virtual void vf58(void) {}
    virtual void Event(void) {}

    s32 start;  // offset 0x4
    s32 state;  // offset 0x8
};

extern LocString gNoSoundName;

// The mixer used when there is no sound device.
class NullMixer : public Mixer {
public:
    NullMixer(void) { memset(data, 0, sizeof(data)); }
    virtual ~NullMixer(void);
    virtual const char* Name(void) { return gNoSoundName.Get(); }
    virtual MixerCaps* Caps(void) { return (MixerCaps*)data; }
    virtual int vf14(void) { return 1; }
    virtual int Begin(void) { return 1; }
    virtual void SetListeners(void* listeners) {}
    virtual void End(void) {}
    virtual Sound* CreateSound(const char* name, int mode, int unscaled) { return new ("Null Sound") NullSound; }

    u32 data[3];  // offset 0x4: the caps
};

struct VolumeHandle {
    f32 volume;   // offset 0x0
    void* owner;  // offset 0x4
};

struct VolumeHandles {
    VolumeHandle h[8];  // offset 0x0
    s32 count;          // offset 0x40
};

struct MixerList {
    Mixer* list[6];  // offset 0x0
    s32 count;       // offset 0x18
    s32 current;     // offset 0x1C
};

f32 gMixerEffectsVolume = 1.0f;  // effects volume setting
f32 gEffectiveEffectsVolume = 1.0f;  // effective effects volume
s32 gSoundMode = 1;     // sound mode
int gMixerOptionCallback = -1;    // settings callback handle
s32 gMixerSoundQuality;         // quality
MixerList gMixerListData;
VolumeHandles gMixerVolumeHandles;
LocString gNoSoundName("Sound:NoSound");

extern "C" {

void SetEffectsVolume(f32 v);
void SetSoundQuality(s32 q);

f32 ApplyVolumeModifiers(f32 v) {
    VolumeHandle* h = gMixerVolumeHandles.h;
    for (int i = 0; i < gMixerVolumeHandles.count; i++, h++) {
        if (h->owner) {
            v *= h->volume;
        }
    }
    return v;
}

void UpdateEffectsVolume(void) { gEffectiveEffectsVolume = ApplyVolumeModifiers(gMixerEffectsVolume); }

void LoadAudioSettingsFromConfig(void) {
    GetOrSetOptionFloat(4, "effects_volume", &gMixerEffectsVolume);
    SetEffectsVolume(gMixerEffectsVolume);
    SyncOptionInt(4, "quality", &gMixerSoundQuality);
    SetSoundQuality(gMixerSoundQuality);
}

void SyncProfileEffectsVolume(int ident, int event) {
    f32 v = 1.0f;
    switch (event) {
    case kIdentSelected:
        GetOrSetOptionFloat(ident + 0xC, "player_sfx_vol", &v);
        SetOptionFloatValue(4, "effects_volume", v);
        SetEffectsVolume(v);
        break;
    case kIdentPreSave:
    case kIdentLeaving:
        GetOrSetOptionFloat(4, "effects_volume", &v);
        SetOptionFloatValue(ident + 0xC, "player_sfx_vol", v);
        break;
    case kIdentCleared:
        SetOptionFloatValue(4, "effects_volume", v);
        SetEffectsVolume(v);
        break;
    }
}

void InitializeAudioMixer(int create) {
    switch (GetConsoleSoundMode()) {
    default:
    case 1:
        gSoundMode = 1;
        break;
    case 2:
        gSoundMode = 2;
        break;
    case 0:
        gSoundMode = 0;
        break;
    }
    gMixerVolumeHandles.count = 0;
    if (create) {
        memset(&gMixerListData, 0, sizeof(gMixerListData));
        Mixer* m = new ("Null Mixer") NullMixer;
        gMixerListData.list[gMixerListData.count] = m;
        gMixerListData.count++;
        CreateVoiceSoundMixer();
    }
    SyncOptionInt(4, "mixer", &gMixerListData.current);
    if (gMixerListData.current < 0 || gMixerListData.current >= gMixerListData.count) {
        gMixerListData.current = 0;
    }
    SetOptionFloatValue(4, "effects_volume", 1.0f);
    LoadAudioSettingsFromConfig();
    gMixerOptionCallback = RegisterOptionCallback("Mixer", LoadAudioSettingsFromConfig);
    IdentRegisterCallback(SyncProfileEffectsVolume);
}

s32 GetMixerCount(void) { return gMixerListData.count; }

Mixer* GetMixerByIndex(int i) { return gMixerListData.list[i]; }

void SetCurrentMixerIndex(s32 i) { gMixerListData.current = i; }

s32 GetCurrentMixerIndex(void) { return gMixerListData.current; }

void ShutdownMixer(int destroy) {
    Mixer** m;
    VolumeHandle* h;
    int i;
    int j;
    h = gMixerVolumeHandles.h;
    for (i = 0; i < gMixerVolumeHandles.count; h++, i++) {
        if (h->owner) {
            GamePanic("mixer: \"%s\" never destroyed their volume handle", h->owner);
        }
    }
    if (destroy) {
        m = gMixerListData.list;
        for (j = 0; j < gMixerListData.count; m++, j++) {
            delete *m;
        }
    }
    SetOptionInt(4, "mixer", gMixerListData.current);
    SetOptionFloatValue(4, "effects_volume", gMixerEffectsVolume);
    SetOptionInt(4, "quality", gMixerSoundQuality);
    RemoveOptionCallback(gMixerOptionCallback, LoadAudioSettingsFromConfig);
}

void AddSoundMixer(Mixer* m, int dontCare) {
    if (strncmp(m->Name(), "Dream 9407,", 11) == 0) {
        DebugPrint("tossing bogus mixer: %s", m->Name());
        delete m;
    } else if ((u32)gMixerListData.count < 6) {
        int ok = dontCare == 0;
        if (dontCare == 1 && m->Begin()) {
            ok = 1;
            m->End();
        }
        if (ok) {
            gMixerListData.list[gMixerListData.count++] = m;
        } else {
            delete m;
        }
    } else {
        DebugPrint("too many sound devices: %s", m->Name());
        delete m;
    }
}

// Dead-stripped in the game; kept so their strings land in the pool in the original order.
const char* MixerLocationName(int loc) {
    switch (loc) {
    case 0:
        return "LOC_HARDWARE3D";
    case 1:
        return "LOC_HARDWARE";
    case 2:
        return "LOC_SOFTWARE";
    }
    return "LOC_DONTCARE";
}

const char* MixerQualityName(int q) {
    if (q == 0) {
        return "Sound:Quality:Great";
    }
    if (q == 1) {
        return "Sound:Quality:Awesome";
    }
    return "Sound:Quality:Incredible";
}

f32 GetEffectsVolume(void) { return gEffectiveEffectsVolume; }

void SetEffectsVolume(f32 v) {
    f32 t = MIN(1.0f, v);
    gMixerEffectsVolume = MAX(t, 0.0f);
    SetOptionFloatValue(4, "effects_volume", gMixerEffectsVolume);
    UpdateEffectsVolume();
}

void SetSoundQuality(s32 q) {
    if (q >= 0 && q <= 2) {
        gMixerSoundQuality = q;
    } else {
        gMixerSoundQuality = 0;
    }
}

s32 GetSoundQuality(void) { return gMixerSoundQuality; }

void MixerSetSoundMode(int) { DebugPrint("mixer: MixerSetSoundMode is a NOOP"); }

// Dead-stripped in the game (sound mode name).
const char* MixerSoundModeName(void) { return "Surround"; }

s32 GetSoundMode(void) { return gSoundMode; }

VolumeHandle* AllocateVolumeHandle(void* owner) {
    VolumeHandle* h = NULL;
    if ((u32)gMixerVolumeHandles.count < 8) {
        h = &gMixerVolumeHandles.h[gMixerVolumeHandles.count++];
        h->owner = owner;
        h->volume = 1.0f;
    }
    return h;
}

void FreeVolumeHandle(VolumeHandle** ph) {
    if (*ph) {
        (*ph)->owner = NULL;
        while (gMixerVolumeHandles.count > 0) {
            if (gMixerVolumeHandles.h[gMixerVolumeHandles.count - 1].owner) {
                break;
            }
            gMixerVolumeHandles.count--;
        }
        UpdateEffectsVolume();
        *ph = NULL;
    }
}

void SetVolumeClamped(VolumeHandle* h, f32 v) {
    if (h) {
        f32 t = MIN(1.0f, v);
        h->volume = MAX(t, 0.0f);
        UpdateEffectsVolume();
    }
}

f32 fn_802091CC(void) { return ApplyVolumeModifiers(1.0f); }

}  // extern "C"

NullMixer::~NullMixer(void) {}

int Mixer::vf14(void) { return 0; }
