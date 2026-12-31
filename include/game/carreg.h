#ifndef GAME_CARREG_H
#define GAME_CARREG_H

#include "game/common.h"

// carreg.cpp's registry of up to 12 objects looked up by id.

struct RegPair {
    // Unused: nothing registers a RegUser (rivals are off), so no pair is set. The other driver's ID.
    s32 key;    // offset 0x0
    // Unused: as key. The rating Find returns for that driver.
    s32 value;  // offset 0x4
};

// RegUser's rating table. Find returns the first matching value or zero when no key matches.
struct RegMap {
    // Returns the first value for key, or 0. Only the rival rating lookup uses it, and rivals are never enabled.
    s32 Find(s32 key) const {
        int i;
        for (i = 0; i < count; i++) {
            if (key == pairs[i].key) {
                return pairs[i].value;
            }
        }
        return 0;
    }
    // Unused: nothing registers a RegUser (rivals are off), so no table is filled. Up to 11 driver, rating pairs.
    RegPair pairs[11];  // offset 0x0
    // Unused: nothing registers a RegUser (rivals are off), so no table is filled. Pairs in use; Find scans them.
    s32 count;          // offset 0x58
};

// A driver in the car registry, with a rating for each other driver.
struct RegUser {
    s32 id;      // offset 0x0: the driver
    u8 pad4[0x30 - 0x4];
    // The unused rival picker would look up another driver's rating by ID and get zero for a missing key.
    RegMap map;  // offset 0x30
    u8 pad8C[0xE8 - 0x8C];
    // Unused rival ID. With rivals enabled, a listed match would mark the other driver with gem 2.
    s32 regId;   // offset 0xE8
    u8 padEC[0xF0 - 0xEC];
    // Tests for any nonzero active value. Registry code reads the field separately and never calls this member.
    int IsActive(void) const { return active != 0; }
    // Unused with rivals off. Nonzero selects the slot check. Zero would test whether the rival is listed instead.
    s32 active;  // offset 0xF0
    u8 padF4[0xF8 - 0xF4];
    // Unused rival tag comparison against the other driver's ID. An inactive user would return -1 instead.
    s32 slot;    // offset 0xF8
};

// Holds up to twelve RegUser pointers. Car registry lookup returns the first ID match or null.
struct RegTable {
    // Starts the registry with no entries by zeroing count alone.
    RegTable(void) { count = 0; }
    // Leaves the registered users alone when the table goes out of scope.
    ~RegTable(void) {}
    // Unused pointers searched in order for the first matching driver ID. The global table count stays zero.
    RegUser* items[12];  // offset 0x0
    // The rival registry stays empty. Rival selection and tags are disabled, so neither runs the ID search.
    s32 count;            // offset 0x30
};

RegUser* FindCarRegEntry(s32 id);
s32 GetRegUserRating(RegUser* u, s32 key);
int IsRegUserActive(RegUser* u);
s32 GetRegUserSlot(RegUser* u);
int IsRegUserListed(const RegUser* u);

#endif
