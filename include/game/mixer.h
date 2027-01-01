#ifndef GAME_MIXER_H
#define GAME_MIXER_H
// Sound output (mixer.cpp). Both mixers are registered. VoiceSoundMixer in voicesnd.cpp handles playback.
#include "game/common.h"

class Sound;

// What a mixer supports (field names from soundmgr.cpp).
struct MixerCaps {
    // Zero on both mixers. Even nonpositional sounds go through the capability checks before choosing a mode.
    u8 noPositional;  // offset 0x0
    // Neither mixer offers hardware 3D. Voice gets pan mode 1. The unselected Null mixer would get mode 2.
    s32 has3D;        // offset 0x4
    s32 hasPan;       // offset 0x8 (the voice mixer reports 0x20)
};

// SoundManager creates voices and passes listeners here. The sample and package calls come from sound.cpp.
class Mixer {
public:
    // Does no mixer registration or device setup. The mixer list is populated outside this constructor.
    Mixer(void) {}
    // Adds no device shutdown when the mixer list deletes an entry.
    virtual ~Mixer(void) {}
    virtual const char* Name(void) = 0;
    virtual MixerCaps* Caps(void) = 0;
    virtual int vf14(void);
    virtual int Begin(void) = 0;
    virtual Sound* CreateSound(const char* name, int mode, int unscaled) = 0;
    virtual void SetListeners(void* listeners) = 0;
    virtual void End(void) = 0;
    virtual void StopAll(void);
    // Null mixer fallback that ignores the sample file. The shipped mixer setting sends racesnd.res to VoiceSoundMixer.
    virtual void LoadSamples(const char* name) {}
    virtual void CacheSample(const char* package, const char* sample);
    // Null mixer fallback that ignores the package name. The shipped mixer setting selects VoiceSoundMixer.
    virtual void LoadPackage(const char* a) {}
    // Null mixer fallback that frees no samples. The shipped mixer setting uses VoiceSoundMixer's release instead.
    virtual void ReleaseSamples(void) {}
    virtual void vf3C(void);
    virtual void vf40(void);
    virtual void vf44(void);
};

struct VolumeHandle;

// Device list and settings. GetEffectsVolume includes the temporary factors. SetEffectsVolume sets the base.

void InitializeAudioMixer(int create);
s32 GetMixerCount(void);
Mixer* GetMixerByIndex(int i);
void SetCurrentMixerIndex(s32 i);
s32 GetCurrentMixerIndex(void);
void ShutdownMixer(int destroy);
void AddSoundMixer(Mixer* m, int dontCare);
f32 GetEffectsVolume(void);
void SetEffectsVolume(f32 volume);
void SetSoundQuality(s32 quality);
s32 GetSoundQuality(void);
void MixerSetSoundMode(int );
s32 GetSoundMode(void);
// A handle multiplies effects volume until freed. New handles start at 1.
VolumeHandle* AllocateVolumeHandle(const char* owner);
void FreeVolumeHandle(VolumeHandle** ph);
void SetVolumeClamped(VolumeHandle* volume_handle, f32 volume);
f32 GetMasterVolumeModifier(void);

#endif
