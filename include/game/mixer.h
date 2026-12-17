#ifndef GAME_MIXER_H
#define GAME_MIXER_H
// A sound device (mixer.cpp's NullMixer, voicesnd's VoiceSoundMixer): creates the device Sounds and is told about
// the listeners. sound.cpp and soundmgr.cpp define a few defaults; the vtable lives with mixer.cpp's vf14. Slot
// signatures follow VoiceSoundMixer's overrides. One declaration for every unit (port ODR work, 2026-11-16).
// vfXX names unproven.
#include "game/common.h"

class Sound;

// What a mixer supports (field names from soundmgr.cpp).
struct MixerCaps {
    u8 noPositional;  // offset 0x0
    s32 has3D;        // offset 0x4
    s32 hasPan;       // offset 0x8 (the voice mixer reports 0x20)
};

class Mixer {
public:
    Mixer(void) {}
    virtual ~Mixer(void) {}
    virtual const char* Name(void) = 0;
    virtual MixerCaps* Caps(void) = 0;
    virtual int vf14(void);
    virtual int Begin(void) = 0;
    virtual Sound* CreateSound(const char* name, int mode, int unscaled) = 0;
    virtual void SetListeners(void* listeners) = 0;
    virtual void End(void) = 0;
    virtual void StopAll(void);
    virtual void LoadSamples(const char* name) {}
    virtual void CacheSample(const char* package, const char* sample);
    virtual void LoadPackage(const char* a) {}
    virtual void ReleaseSamples(void) {}
    virtual void vf3C(void);
    virtual void vf40(void);
    virtual void vf44(void);
};

struct VolumeHandle;

// mixer.cpp's functions, as it defines them.

extern "C" {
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
VolumeHandle* AllocateVolumeHandle(const char* owner);
void FreeVolumeHandle(VolumeHandle** ph);
void SetVolumeClamped(VolumeHandle* volume_handle, f32 volume);
f32 GetMasterVolumeModifier(void);
}

#endif
