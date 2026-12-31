#ifndef GAME_STRINGLIST_H
#define GAME_STRINGLIST_H
#include "game/ptrint.h"
// count is the capacity and used the number of items; Add also adds 1 to added.
// The name is the game's allocation tag "StringList" (uitable.cpp).
class StringList {
public:
    StringList(int capacity, int item_length);
    ~StringList(void);
    char* Get(int i, int* flag) const;
    // Append a copied text entry and its integer flag (stored in the extra byte).
    void Add(const char* text, int flag);

    // Allocated string slots. Add silently stops at capacity and destruction frees even the unused slots.
    signed long count;     // offset 0x0
    // Bytes reserved for the string including its terminator. The extra byte at index len holds the item's flag.
    signed long len;       // offset 0x4
    // Strings added so far; Add copies into items[used] and stops at count.
    signed long used;      // offset 0x8
    signed long added;     // offset 0xC: never set by the constructor; ListBox watches it for changes
    // Each slot holds len bytes of text including the terminator, then a flag byte that Get can return separately.
    char** items;  // offset 0x10
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char StringListObservedSize20[sizeof(StringList) == 20 ? 1 : -1];
#endif
typedef char StringListUsedOffset8[((UPtrInt)&((StringList*)0)->used) == 8 ? 1 : -1];
typedef char StringListAddedOffset12[((UPtrInt)&((StringList*)0)->added) == 12 ? 1 : -1];

#endif
