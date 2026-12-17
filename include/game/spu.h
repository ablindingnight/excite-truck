#ifndef GAME_SPU_H
#define GAME_SPU_H
#include "game/common.h"

#ifdef __cplusplus
struct SpuSample;
#endif

extern "C" {
extern volatile u8 gSpuRefilling;
}

#ifdef __cplusplus
extern "C" {
#endif

void LoadSpuPackage(const char* name);
void DtkEnd(void);
void InitDtk(void);
void UpdateSpuVoices(void);
void ReleaseSpuSamplesAndPackages(void);
void SetSpuOutputMode(int mode);
void SpuBegin(void);
void SpuCacheSample(int package, int sample);
void SpuFormatVoiceStatus(int arg0, char* arg1);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void SpuNotifyRemoteConnection(int channel, int result);
void SpuResetRemoteVolumes(void);
void SpuShutdown(void);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
SpuSample *GetSpuSample(const char* name);
#ifdef __cplusplus
}
#endif

#endif
