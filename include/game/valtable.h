#ifndef GAME_VALTABLE_H
#define GAME_VALTABLE_H
// Binary value tables. Use LoadValueTable for required data and TryLoadValueTable for optional data.
// FreeValueTable releases the reference acquired by either loader.
#include "game/common.h"

ValueTable* LoadValueTableFile(const char* name, int quiet);
ValueTable* LoadValueTable(const char* name);     // load a .val table; stops the game if it is missing
ValueTable* TryLoadValueTable(const char* name);  // the same, but quiet if it is missing
void FreeValueTable(ValueTable* table);
ValueTable* ValueFileLoadHumanReadable(const char* name, const char*, const char*);
ValueNode* GetEmptyValueNode(void);

#endif
