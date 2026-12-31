#ifndef GAME_TABLEREF_H
#define GAME_TABLEREF_H
// RAII reference to a loaded ValueNode table (used by arenabnd, trackobj, and betarace).
#include "game/common.h"

// Named value node lookup used by LoadTuning and LoadTrackObjects. If the arena bound
// table yields no node, it tries the arena event node.
struct TableRef {
    // Unused default table reference. Starts with a null node and leaves the other word untouched.
    TableRef(void) { node = 0; }
    TableRef(const char* what, const char* name);
    ~TableRef(void);
    // The named node: the external bound table's child when it has one, else the event node's; 0 when neither has it.
    ValueNode* node;  // offset 0x0
    u32 unk4;         // offset 0x4, never read
};

#endif
