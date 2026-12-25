#ifndef GAME_STRINGLIST_H
#define GAME_STRINGLIST_H
#include "game/ptrint.h"
// Actual producer fields. count is capacity; used+8 is live entries.
// added+12 keeps the existing producer name; no new initialization guarantee.
// The name is the game's allocation tag "StringList" (uitable.cpp).
class StringList {
public:
    StringList(int capacity, int item_length);
    ~StringList(void);
    char* Get(int i, int* flag) const;

    signed long count;     // offset 0x0
    signed long len;       // offset 0x4
    signed long used;      // offset 0x8
    signed long added;     // offset 0xC
    char** items;  // offset 0x10
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char StringListObservedSize20[sizeof(StringList) == 20 ? 1 : -1];
#endif
typedef char StringListUsedOffset8[((UPtrInt)&((StringList*)0)->used) == 8 ? 1 : -1];
typedef char StringListAddedOffset12[((UPtrInt)&((StringList*)0)->added) == 12 ? 1 : -1];

// Append a copied text entry and its integer flag (stored in the extra byte).
void StringListAdd(StringList* list, const char* text, int flag);

#endif
