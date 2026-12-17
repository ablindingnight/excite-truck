#ifndef GAME_TRKEFX_H
#define GAME_TRKEFX_H
// trkefx.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

ValueNode*FindTrackEffectNode(const char* name);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
ValueTable* GetTrackEffectTable(int index);
void FreeTrackEffectTables(void);
void InitTrackEffectTables(void);
#ifdef __cplusplus
}
#endif

#endif
