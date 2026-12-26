// TEV stages and rendering state.
#ifndef GAME_TEV_H
#define GAME_TEV_H

#include "game/common.h"

void SetupTextureGeneration(void);
void ResetTevSwapModes(void);
void SetupGlareTev(void);
void EndGlareTev(void);
void SetupEnvIndirectTev(void);
void ResetTevSwapTableAndIndirect(void);
void SetupNormalTexGenTev(void);
void ResetTevSwap0(void);
void SetupTevEnvA(void);
void ResetTevSwap01(void);
void SetupTexEnvIndirectTev(void);
void ResetTevSwapAndIndirect(void);
void SetupTexEnvIndirectBase2Tev(void);
void ResetTevSwap012AndIndirect(void);
void SetupSpecularTev(void);
void ResetSpecularTevSwap(void);
void SetupOceanTev(void);
void EndOceanTev(void);
void SetupGroundTev(void);
void SetupGroundAlphaTev(void);
void SetupGroundBatchTev(void);
void SetupGroundBatchAlphaTev(void);
void SetupGroundCpuLitTev(void);
void SetupGroundCpuLitAlphaTev(void);
void SetupGroundLayersTev(void);
void SetupTevEnvMapModulation(void);
void ResetTevEnvMapModulation(void);

#endif
