#ifndef GAME_SPU_H
#define GAME_SPU_H

// Low-level Wii AX/DSP voice and audio output-mode interface (spu.cpp; called by voicesnd, sdmp3, kernel, discerr,
// homebtn, rjoy and sounddash; mixer and sysconfig use SoundOutputMode).
#include "game/common.h"

enum SpuOutputModeCacheState {
    kSpuOutputModeUnapplied = -1,
};


enum SoundOutputMode {
    kSoundMono = 0,
    kSoundStereo = 1,
    kSoundSurround = 2,
};


struct SpuSample;
struct SpuVoice;

void SpuApplySpeakerVolume(void);
void SpuBegin(void);
void SpuShutdown(void);
void SpuCacheSample(const char* package, const char* sample);
void LoadSpuPackage(const char* name);
void ReleaseSpuSamplesAndPackages(void);
SpuSample *GetSpuSample(const char* name);
SpuSample* CreateSpuStream(const char* name, u32 size, int format, int (*fill)(void*, int, int), int arg);
void FreeSpuStream(SpuSample* sample);
void ReleaseSpuSample(SpuSample* sample);
f32 GetSpuSampleLength(SpuSample* sample);
const char* SpuGetSampleName(SpuSample* sample);
SpuVoice* SpuAllocVoice(SpuSample* sample);
void FreeSpuVoice(SpuVoice* voice);
void PlaySpuVoice(SpuVoice* voice);
void PlaySpuVoiceLooped(SpuVoice* voice);
void SpuStopVoice(SpuVoice* voice);
void SetSpuVoiceVolume(SpuVoice* voice, f32 volume);
void SetSpuVoicePan(SpuVoice* voice, f32 pan);
void SetSpuVoiceDepth(SpuVoice* voice, f32 depth);
void SetSpuVoicePitch(SpuVoice* voice, f32 pitch);
void SetSpuVoiceParam0(SpuVoice* voice, f32 value);
void SetSpuVoiceParam1(SpuVoice* voice, f32 value);
void SetSpuVoiceParam2(SpuVoice* voice, f32 value);
void SpuSetVoiceRemotes(SpuVoice* voice, int remotes);
void SetSpuOutputMode(int mode);
void UpdateSpuVoices(void);
void InitDtk(void);
void DtkEnd(void);
void SpuFormatVoiceStatus(int voice, char* text);
void SpuNotifyRemoteConnection(int channel, int result);
// Empty. VoiceSoundMixer::vf40 / vf44 call them, and nothing calls those.
extern "C" {
void fn_802E5824(void);
void fn_802E5828(void);
}
void LoadSpuSampleSet(const char* name);
extern volatile u8 gSpuRefilling;

#endif
