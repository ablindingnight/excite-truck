#ifndef GAME_ARRAYBASE_H
#define GAME_ARRAYBASE_H

#include "game/common.h"

// A data/count/capacity array view (evpath, frname, gtext); members are instantiated only where used. Names
// unproven.
template <typename T>
class ArrayBase {
public:
    ~ArrayBase(void) {
        data = 0;
        count = 0;
        cap = 0;
    }
    int Count(void) const { return count; }
    T& At(int i) { return data[i]; }
    void Add(T v) {
        int n = count++;
        data[n] = v;
    }
    T& AppendSlot(void) {
        return data[count++];
    }
    template <typename V>
    int Find(V* key) {
        V* v = key;
        for (int i = 0; i < Count(); i++) {
            if ((V*)data[i] == v) {
                return i;
            }
        }
        return -1;
    }
    // Remove a matching key; fill its slot with the last element.
    template <typename V>
    void Remove(const V& v) {
        int i = Find(v);
        if (i == -1) {
            return;
        }
        if (i >= 0 && i < count) {
            int last = count - 1;
            if (i != last) {
                data[i] = data[last];
            }
            count--;
        }
    }
    // Search by a key passed by const reference and read in place (no local copy): the list's data pointer is
    // loaded before the key (evpath's `*sel = list.IndexOf(current)`). Find copies its key first. Name unproven.
    template <typename V>
    int IndexOf(const V& v) {
        for (int i = 0; i < Count(); i++) {
            if ((u8*)data[i] == (u8*)v) {  // a pointer compare (cmplw, element first), as in Find
                return i;
            }
        }
        return -1;
    }
    T* data;    // offset 0x0
    s32 count;  // offset 0x4
    s32 cap;    // offset 0x8
};

#endif
