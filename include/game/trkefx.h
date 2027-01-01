#ifndef GAME_TRKEFX_H
#define GAME_TRKEFX_H
// Track effects can use the first section with a given name or search all loaded tables.
#include "game/common.h"

void InitTrackEffectTables(void);
void FreeTrackEffectTables(void);
ValueNode* FindTrackEffectNode(const char* name);
ValueTable* GetTrackEffectTable(int index);

#endif
