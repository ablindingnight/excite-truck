#ifndef GAME_SPU_H
#define GAME_SPU_H
#include "game/common.h"

extern "C" {
extern volatile u8 gSpuRefilling;
}

#ifdef __cplusplus
extern "C" {
#endif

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

#endif
