// Mixer: the list of sound devices ("mixers"), the effects volume setting and
// the volume handles that scale it, plus the null mixer and its null sounds used when there is no
// sound device.
// Also the quality setting; the NullMixer is registered beside the real VoiceSoundMixer.
// Talks to: voicesnd (real mixer), options, ident; used by soundmgr.
#include "game/spu.h"
#include "game/ident.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/options.h"
#include "game/kernel.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/mixer.h"
#include "game/locstring.h"
#include "macros.h"
#include "game/identevent.h"
#include "game/sysconfig.h"
#include "game/voicesnd.h"


class LocString;

#include "game/sound.h"
#include "game/floatops.h"

// A sound that only keeps its state.
class NullSound : public Sound {
public:
    NullSound(void) { state = 3; }
    virtual ~NullSound(void) {}
    virtual int IsValid(void) { return 1; }
    // Records the current millisecond reading and marks the null sound as playing.
    virtual void Play(void) {
        start = GetMilliseconds();
        state = 1;
    }
    // Starts the null sound just like Play, with no separate loop flag or change to the timeout.
    virtual void PlayLooped(void) {
        start = GetMilliseconds();
        state = 1;
    }
    virtual void Stop(void) { state = 3; }
    virtual void Pause(void) { state = 2; }
    virtual void Resume(void) { state = 1; }
    // Sets state to 3 once the clock passes start plus 2000 milliseconds, even if paused, then returns state.
    virtual int State(void) {
        if (start + 2000 < GetMilliseconds()) {
            state = 3;
        }
        return state;
    }
    virtual void SetPitch(f32 v) {}
    virtual void SetPan(f32 v) {}
    virtual void SetDepth(f32 v) {}
    virtual void SetVolume(f32 v) {}
    virtual int Has3D(void) { return 0; }
    virtual void Set3D(const ValVec3* vel, const ValVec3* pos) {}
    virtual void vf58(void) {}
    virtual void Event(s32* ev) {}

    s32 start;  // offset 0x4
    s32 state;  // offset 0x8
};

extern LocString gNoSoundName;

// The mixer used when there is no sound device.
class NullMixer : public Mixer {
public:
    NullMixer(void) { memset(&caps, 0, sizeof(caps)); }
    virtual ~NullMixer(void);
    virtual const char* Name(void) { return gNoSoundName.Get(); }
    virtual MixerCaps* Caps(void) { return &caps; }
    virtual int vf14(void) { return 1; }
    virtual int Begin(void) { return 1; }
    virtual void SetListeners(void* listeners) {}
    virtual void End(void) {}
    virtual Sound* CreateSound(const char* name, int mode, int unscaled) { return new ("Null Sound") NullSound; }

    MixerCaps caps;  // offset 0x4
};

struct VolumeHandle {
    f32 volume;         // offset 0x0
    const char* owner;  // offset 0x4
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
s32 gSoundMode = kSoundStereo;     // sound mode
int gMixerOptionCallback = -1;    // settings callback handle
s32 gMixerSoundQuality;         // quality
MixerList gMixerListData;
VolumeHandles gMixerVolumeHandles;
LocString gNoSoundName("Sound:NoSound");

// Multiplies the volume by every volume handle in use.
f32 ApplyVolumeModifiers(f32 volume) {
    VolumeHandle* volume_handle = gMixerVolumeHandles.h;
    for (int i = 0; i < gMixerVolumeHandles.count; i++, volume_handle++) {
        if (volume_handle->owner) {
            volume *= volume_handle->volume;
        }
    }
    return volume;
}

void UpdateEffectsVolume(void) { gEffectiveEffectsVolume = ApplyVolumeModifiers(gMixerEffectsVolume); }

// Reads effects_volume and quality from option set 4 and applies them (volume clamped to 0 to 1; quality outside 0 to
// 2 becomes 0).
void LoadAudioSettingsFromConfig(void) {
    GetOrSetOptionFloat(4, "effects_volume", &gMixerEffectsVolume);
    SetEffectsVolume(gMixerEffectsVolume);
    SyncOptionInt(4, "quality", &gMixerSoundQuality);
    SetSoundQuality(gMixerSoundQuality);
}

// Keeps the effects volume per profile: on select it loads the profile's player_sfx_vol; on leaving and before a save
// it stores the current volume there; on clear it resets to 1.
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
        GetOrSetOptionFloat(4, "effects_volume", &v);  // SOUND section
        SetOptionFloatValue(ident + 0xC, "player_sfx_vol", v);
        break;
    case kIdentCleared:
        SetOptionFloatValue(4, "effects_volume", v);
        SetEffectsVolume(v);
        break;
    }
}

// Takes the console sound mode (stereo unless it is surround or mono) and clears the volume handle count. With create
// it makes the mixer list: the null mixer, then the voice mixer. Then reads the selected mixer (0 when out of range),
// resets effects_volume to 1, loads the audio settings, and hooks the option and profile callbacks.
void InitializeAudioMixer(int create) {
    switch (GetConsoleSoundMode()) {
    default:
    case kSoundStereo:
        gSoundMode = kSoundStereo;
        break;
    case kSoundSurround:
        gSoundMode = kSoundSurround;
        break;
    case kSoundMono:
        gSoundMode = kSoundMono;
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

// A volume handle that was never freed is a fatal error. Deletes the mixers when destroy is set, saves mixer,
// effects_volume and quality to the options and removes the option callback.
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

// Adds a mixer (6 at most). A device named "Dream 9407,..." is thrown away; dontCare 0 keeps it, 1 keeps it only if
// its Begin succeeds, anything else drops it; a full list drops it too.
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

// Dead-stripped in the game.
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

// Not in the shipped game (stripped by the linker).
const char* MixerQualityName(int quality) {
    if (quality == 0) {
        return "Sound:Quality:Great";
    }
    if (quality == 1) {
        return "Sound:Quality:Awesome";
    }
    return "Sound:Quality:Incredible";
}

f32 GetEffectsVolume(void) { return gEffectiveEffectsVolume; }

// Clamps the volume to 0 to 1, stores it in the options and updates the effective volume.
void SetEffectsVolume(f32 volume) {
    f32 t = MinF(1.0f, volume);
    gMixerEffectsVolume = MaxF(t, 0.0f);
    SetOptionFloatValue(4, "effects_volume", gMixerEffectsVolume);
    UpdateEffectsVolume();
}

// Quality 0 to 2; any other value becomes 0.
void SetSoundQuality(s32 quality) {
    if (quality >= 0 && quality <= 2) {
        gMixerSoundQuality = quality;
    } else {
        gMixerSoundQuality = 0;
    }
}

s32 GetSoundQuality(void) { return gMixerSoundQuality; }

void MixerSetSoundMode(int) { DebugPrint("mixer: MixerSetSoundMode is a NOOP"); }

// Dead-stripped in the game (sound mode name).
const char* MixerSoundModeName(void) { return "Surround"; }

s32 GetSoundMode(void) { return gSoundMode; }

// Gives out the next of 8 handle slots (volume 1) for the owner; NULL once the slot count reaches 8 (freed slots are
// reclaimed only from the end).
VolumeHandle* AllocateVolumeHandle(const char* owner) {
    VolumeHandle* h = NULL;
    if ((u32)gMixerVolumeHandles.count < 8) {
        h = &gMixerVolumeHandles.h[gMixerVolumeHandles.count++];
        h->owner = owner;
        h->volume = 1.0f;
    }
    return h;
}

// Frees the handle, trims unused handles off the end, updates the effective volume and sets *ph to NULL.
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

// Sets the handle's volume, clamped to 0 to 1, and updates the effective volume; NULL is ignored.
void SetVolumeClamped(VolumeHandle* volume_handle, f32 volume) {
    if (volume_handle) {
        f32 t = MinF(1.0f, volume);
        volume_handle->volume = MaxF(t, 0.0f);
        UpdateEffectsVolume();
    }
}

f32 GetMasterVolumeModifier(void) { return ApplyVolumeModifiers(1.0f); }

NullMixer::~NullMixer(void) {}

int Mixer::vf14(void) { return 0; }
