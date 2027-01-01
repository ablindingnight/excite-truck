// Sound output and effects volume. Menus, Excite Race, Challenge, Versus, Tutorial and replays share one mixer.
// 1. At sound startup take mono, stereo or surround from the Wii. Register Null (0) and Voice (1). The SOUND
//    section of default.opt selects Voice and quality 2 (24 voices in soundmgr.cpp). Startup replaces the file's
//    effects_volume of 0.7 with 1. Loading saved options reapplies volume and quality without switching mixers.
// 2. Selecting a profile loads its player_sfx_vol (default 1). Leaving or saving copies the base setting back.
//    Clearing the profile resets effects volume to 1. Options and the race volume panel can change it.
// 3. Effective volume = base (0 to 1) times all held volume factors (up to eight). Race fades scale it with
//    visibility. The pause menu sets its factor to 0 on entry and 1 on exit. These changes leave the base alone.
// 4. Voice applies the product to non-UI sounds. UI callers can still scale their own sounds (PlayUISound does).
//    The separate product without the base runs but does nothing: voicesnd.cpp stores it and never reads it.
// Unused: Null playback (the mixer choice above), old mixer controls (RunOptionsScreen has no caller), the
// sound mode request (Options binds audio to track music), and the three name helpers (no callers).
// Talks to: sound, soundmgr, voicesnd, options, ident, sysconfig.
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

// Unused: only the unselected Null mixer makes these silent sounds. They would just track state and time.
class NullSound : public Sound {
public:
    // Unused silent sound. Would start stopped with no start time set. The shipped mixer is Voice.
    NullSound(void) { state = 3; }
    // Empty destructor for the unused silent sound. Destroy would delete it through the Sound interface.
    virtual ~NullSound(void) {}
    // Unused validity check. Would return true in every playback state.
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
    // Unused stop hook. Would set state 3 without changing the start time.
    virtual void Stop(void) { state = 3; }
    // Unused pause hook. Would set state 2 and leave the two-second timeout running.
    virtual void Pause(void) { state = 2; }
    // Unused resume hook. Would restore state 1 without restarting the timeout.
    virtual void Resume(void) { state = 1; }
    // Sets state to 3 once the clock passes start plus 2000 milliseconds, even if paused, then returns state.
    virtual int State(void) {
        if (start + 2000 < GetMilliseconds()) {
            state = 3;
        }
        return state;
    }
    // Empty pitch setter on the unused silent sound.
    virtual void SetPitch(f32 v) {}
    // Empty stereo pan setter on the unused silent sound.
    virtual void SetPan(f32 v) {}
    // Empty depth setter on the unused silent sound.
    virtual void SetDepth(f32 v) {}
    // Empty volume setter on the unused silent sound.
    virtual void SetVolume(f32 v) {}
    // The unused silent sound reports no native 3D support, which would select software positioning.
    virtual int Has3D(void) { return 0; }
    // Empty position and velocity hook skipped because the silent sound reports no 3D support.
    virtual void Set3D(const ValVec3* vel, const ValVec3* pos) {}
    // Empty vf58 hook with no caller through the Sound interface.
    virtual void vf58(void) {}
    // The unused silent sound would ignore the event passed by GameSound::Step.
    virtual void Event(s32* ev) {}

    // Unused: Play and PlayLooped stamp this. State would report stopped once more than 2000 ms had passed.
    s32 start;  // offset 0x4
    // 1 playing, 2 paused, 3 stopped.
    s32 state;  // offset 0x8
};

extern LocString gNoSoundName;

// Mixer 0 is constructed and listed. Its playback methods are unused because startup selects Voice (see top).
class NullMixer : public Mixer {
public:
    // Clears the capabilities of mixer 0 at startup. The shipped settings select Voice at index 1.
    NullMixer(void) { memset(&caps, 0, sizeof(caps)); }
    virtual ~NullMixer(void);
    // Unused name lookup for the silent mixer. Would return the localized Sound:NoSound label.
    virtual const char* Name(void) { return gNoSoundName.Get(); }
    // The unselected silent mixer would return its own zeroed capabilities, so every sound would be plain (mode 2).
    virtual MixerCaps* Caps(void) { return &caps; }
    // Uncalled mixer hook. The silent mixer returns one here.
    virtual int vf14(void) { return 1; }
    // Unused start hook. Would return success if the sound manager selected the silent mixer.
    virtual int Begin(void) { return 1; }
    // Empty listener update for the unselected silent mixer.
    virtual void SetListeners(void* listeners) {}
    // Unused End hook. The sound manager ends Voice before the mixer list deletes both mixers.
    virtual void End(void) {}
    // Unused factory. Would create a silent sound regardless of name, mode or scaling.
    virtual Sound* CreateSound(const char* name, int mode, int unscaled) { return new ("Null Sound") NullSound; }

    MixerCaps caps;  // offset 0x4
};

struct VolumeHandle {
    // Factor on effects volume while held, initially 1 and clamped to [0, 1] by SetVolumeClamped.
    f32 volume;         // offset 0x0
    // Holder's name, null when free. ShutdownMixer passes a remaining owner's name to GamePanic.
    const char* owner;  // offset 0x4
};

struct VolumeHandles {
    VolumeHandle h[8];  // offset 0x0
    // Slots through the last owner. A gap becomes available again when the slots above it have been freed.
    s32 count;          // offset 0x40
};

struct MixerList {
    Mixer* list[6];  // offset 0x0
    s32 count;       // offset 0x18
    // Index in list, 1 = the Voice mixer; saved as the "mixer" option, 0 if out of range.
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

// Recomputes effects volume by multiplying the base setting by each owned handle's volume.
void UpdateEffectsVolume(void) { gEffectiveEffectsVolume = ApplyVolumeModifiers(gMixerEffectsVolume); }

// Reads effects_volume and quality from option set 4 and applies them (volume clamped to 0 to 1; quality outside 0 to
// 2 becomes 0).
void LoadAudioSettingsFromConfig(void) {
    GetOrSetOptionFloat(4, "effects_volume", &gMixerEffectsVolume);
    SetEffectsVolume(gMixerEffectsVolume);
    SyncOptionInt(4, "quality", &gMixerSoundQuality);
    SetSoundQuality(gMixerSoundQuality);
}

// Select reads the profile's player_sfx_vol (default 1). Leaving and pre-save copy the SOUND base volume back.
// On clear, options.cpp removes the player section and this callback sets the SOUND base to 1.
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

// Sound startup (sound.cpp passes 1). Copy the Wii sound mode, clear the handle count, list Null then Voice
// and select Voice from default.opt. Write effects_volume 1 before reading the settings. Register for option
// loads and profile changes (see above).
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

// Unused: only the old sound menu asks for the count (see top). Both mixers are listed.
s32 GetMixerCount(void) { return gMixerListData.count; }

// Returns a mixer by unchecked index. Startup and sample operations use Voice at index 1.
Mixer* GetMixerByIndex(int i) { return gMixerListData.list[i]; }

// Unused: only the old sound menu sets this index. It would leave the manager's mixer unchanged.
void SetCurrentMixerIndex(s32 i) { gMixerListData.current = i; }

// Returns the current mixer list index.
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

// CreateVoiceSoundMixer adds "Voice Mixer" with dontCare 0 and one slot occupied. Unused: the name rejection,
// Begin probe and full-list path. Null was inserted directly.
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

// Unused: no caller. Stripped from the game.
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

// Unused: no caller. Stripped from the game.
const char* MixerQualityName(int quality) {
    if (quality == 0) {
        return "Sound:Quality:Great";
    }
    if (quality == 1) {
        return "Sound:Quality:Awesome";
    }
    return "Sound:Quality:Incredible";
}

// Returns the cached effects volume after applying volume handle multipliers.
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

// Returns the quality index used to select the voice budget.
s32 GetSoundQuality(void) { return gMixerSoundQuality; }

// Unused: the live Options audio choice changes track music. This stub would call silent DebugPrint.
void MixerSetSoundMode(int) { DebugPrint("mixer: MixerSetSoundMode is a NOOP"); }

// Unused: no caller. Stripped from the game.
const char* MixerSoundModeName(void) { return "Surround"; }

// Returns the mono, stereo or surround mode chosen at mixer initialization.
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

// Multiplies owned handle volumes starting at 1. Voice saves the result in gVoiceMasterVolume but never reads it.
f32 GetMasterVolumeModifier(void) { return ApplyVolumeModifiers(1.0f); }

// Needs no extra cleanup when the mixer list deletes its silent entry.
NullMixer::~NullMixer(void) {}

// Unused: no caller of mixer slot 0x14. The base implementation returns zero.
int Mixer::vf14(void) { return 0; }
