#ifndef GAME_SIMPLEARRAY_H
#define GAME_SIMPLEARRAY_H
// The game's small array family: one view class and the arrays built on it. The game tags the storage of one of them
// "MechaSimpleArray_tab" (ring.cpp); the tags "dsa_buf", "overlay_dsa" and "overlaycmd_dsa" belong to the heap one.
#include "game/common.h"
#include "game/mem.h"

// A counted view over storage owned by someone else. The capacity never grows.
template <class T>
struct SimpleArray {
    // Starts empty with the supplied storage and capacity, defaulting to a null pointer and zero capacity.
    SimpleArray(T* d = 0, int n = 0) {
        data = d;
        cap = n;
        count = 0;
    }
    // Clears the data pointer, count and capacity without freeing the storage.
    ~SimpleArray(void) {
        data = 0;
        count = 0;
        cap = 0;
    }
    // Copies what fits.
    SimpleArray& operator=(const SimpleArray& o) {
        if (&o != this) {
            int c = o.count;
            if (cap < c) {
                c = cap;
            }
            count = c;
            for (int i = 0; i < count; i++) {
                data[i] = o.data[i];
            }
        }
        return *this;
    }
    int Count(void) const { return count; }
    // Tests whether n more elements would fit, allowing an exact fit and defaulting to one element.
    int HasRoom(int n = 1) const { return count + n <= cap; }
    // Returns a writable pointer to slot i without checking how many elements are in use.
    T* At(int i) { return &data[i]; }
    // Indexes the backing array by reference, so callers can replace an element without changing count.
    T& operator[](int i) { return data[i]; }
    // Unused pickup helper. Returns the last counted element by reference without checking for an empty array.
    T& Back(void) { return *At(count - 1); }
    // Resets the count without destroying any elements or releasing their storage.
    void Clear(void) { count = 0; }
    // The next free slot, for the caller to fill.
    T* Add(void) { return &data[count++]; }
    // Appends a copy of v without checking capacity and returns a pointer to the new element.
    T* Push(const T& v) {
        T* p = &data[count++];
        *p = v;
        return p;
    }
    // Returns the first matching element's index, or -1 if none of the counted elements match.
    template <class K>
    int Find(const K& v) const {
        for (int i = 0; i < count; i++) {
            if (data[i] == v) {
                return i;
            }
        }
        return -1;
    }
    // Fills the gap with the last element; the order is not kept.
    void RemoveAt(int i) {
        if (i >= 0 && i < count) {
            if (i != count - 1) {
                T* last = &data[count - 1];
                T* hole = &data[i];
                *hole = *last;
            }
            count--;
        }
    }
    // Drops the last counted element without moving another into its place. An empty array stays empty.
    void RemoveLast(void) { RemoveAt(Count() - 1); }
    // Removes the first match, moving the last element into any gap. A missing value leaves the array unchanged.
    void Remove(const T& v) {
        int i = Find(v);
        if (i != -1) {
            RemoveAt(i);
        }
    }

    // Element storage, set by the derived or owning type (SimpleArray itself never allocates, grows or frees it).
    T* data;    // offset 0x0
    // Elements in use, 0 to cap. Add and Push do not check room; HasRoom is the caller's test.
    s32 count;  // offset 0x4
    // Slots the storage holds, set along with data (Shrink cuts it to count); HasRoom tests it, Add and Push do not.
    s32 cap;    // offset 0x8
};

// N elements stored in the object itself.
template <class T, int N>
struct FixedSimpleArray : SimpleArray<T> {
    // Starts the array empty with room for N elements in its own storage.
    FixedSimpleArray(void) : SimpleArray<T>(storage, N) {}
    // The N slots inside the object; the constructor points data at them, with cap N.
    T storage[N];  // offset 0xC
};

// n elements on the heap, owned.
template <class T>
struct DynamicSimpleArray : SimpleArray<T> {
    // Allocates n elements under the supplied tag or dsa_buf and saves the original pointer for deletion.
    DynamicSimpleArray(int n, const char* tag = "dsa_buf") : SimpleArray<T>(new (tag) T[n], n) { alloc = this->data; }
    // Deletes the entire allocated array, even when its current count is zero.
    ~DynamicSimpleArray(void) { delete[] alloc; }
    // Returns the unused end to the stack allocator, where the array is the newest block.
    void Shrink(void) {
        if (this->count < this->cap) {
            ShrinkStackBlock(alloc, (this->cap - this->count) * sizeof(T));
            this->cap = this->count;
        }
    }
    // The heap block from the constructor (data's first value); the destructor deletes it, Shrink trims its end.
    T* alloc;  // offset 0xC
};

#endif
