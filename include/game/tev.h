// TEV stages and rendering state.
#ifndef GAME_TEV_H
#define GAME_TEV_H

#include "game/common.h"

extern "C" {
void SetupTextureGeneration(void);
void ResetTevSwapModes(void);
void SetupTextureStage0(void);
void EndGlareTev(void);
void SetupTextureAndTevStages(void);
void ResetTevSwapTableAndIndirect(void);
void ConfigureTextureStage0(void);
void ResetTevSwap0(void);
void SetupTevEnvA(void);
void ResetTevSwap01(void);
void ConfigureTextureAndTevStages(void);
void ResetTevSwapAndIndirect(void);
void ConfigureRenderPipeline(void);
void ResetTevSwap012AndIndirect(void);
void SetupTevNormalTexGen(void);
void SetupTevSwapModes(void);
void SetupOceanTev(void);
void EndOceanTev(void);
void SetupGroundTev(void);
void SetupGroundAlphaTev(void);
void SetupGroundBatchTev(void);
void SetupGroundBatchAlphaTev(void);
void SetupTextureStage(void);
void SetupGroundCpuLitAlphaTev(void);
void SetupGroundLayersTev(void);
void SetupTevEnvMapModulation(void);
void ResetTevEnvMapModulation(void);
}

#endif
