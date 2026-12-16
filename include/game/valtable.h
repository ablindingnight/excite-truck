#ifndef GAME_VALTABLE_H
#define GAME_VALTABLE_H
// valtable.cpp: loading and freeing .val value tables. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

ValueTable* LoadValueTableFile(const char* name, int quiet);
ValueTable* LoadValueTable(const char* name);     // load a .val table; stops the game if it is missing
ValueTable* TryLoadValueTable(const char* name);  // the same, but quiet if it is missing
void FreeValueTable(ValueTable* table);
ValueNode* GetEmptyValueNode(void);

ValueTable* ValueFileLoadHumanReadable(const char* name, const char*, const char*);
#ifdef __cplusplus
}
#endif

#endif
