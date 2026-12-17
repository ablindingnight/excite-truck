#ifndef GAME_SPU_H
#define GAME_SPU_H
#include "game/common.h"

struct SpuSample;

extern "C" {
void SpuResetRemoteVolumes(void);
void SpuBegin(void);
void SpuShutdown(void);
void SpuCacheSample(int package, int sample);
void LoadSpuPackage(const char* name);
void ReleaseSpuSamplesAndPackages(void);
SpuSample *GetSpuSample(const char* name);
void SetSpuOutputMode(int mode);
void UpdateSpuVoices(void);
void InitDtk(void);
void DtkEnd(void);
void SpuFormatVoiceStatus(int arg0, char* arg1);
void SpuNotifyRemoteConnection(int channel, int result);
extern volatile u8 gSpuRefilling;
}

#endif
