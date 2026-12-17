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
    virtual void LoadSamples(int a);
    virtual void CacheSample(int a, int b);
    virtual void LoadPackage(const char* a);
    virtual void ReleaseSamples(void);
    virtual void vf3C(void);
    virtual void vf40(void);
    virtual void vf44(void);
};

struct VolumeHandle;

// mixer.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

VolumeHandle* AllocateVolumeHandle(const char* owner);
void FreeVolumeHandle(VolumeHandle** ph);
void SetVolumeClamped(VolumeHandle* volume_handle, f32 volume);
f32 GetEffectsVolume(void);
s32 GetSoundMode(void);
void SetEffectsVolume(f32 volume);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif

s32 GetCurrentMixerIndex(void);
Mixer* GetMixerByIndex(int i);
void MixerSetSoundMode(int );
void SetSoundQuality(s32 quality);
void AddSoundMixer(Mixer* m, int dontCare);
f32 GetMasterVolumeModifier(void);
s32 GetMixerCount(void);
s32 GetSoundQuality(void);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void InitializeAudioMixer(int create);
void SetCurrentMixerIndex(s32 i);
void ShutdownMixer(int destroy);
#ifdef __cplusplus
}
#endif

#endif
