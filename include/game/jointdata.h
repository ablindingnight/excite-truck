// A model file's joint records ('MRJT' chunk), read by joint and obstacles. Names are guesses.
#ifndef GAME_JOINTDATA_H
#define GAME_JOINTDATA_H

#include "game/common.h"
#include "game/math_types.h"

// One joint record in a model's MRJT chunk: "name model" and the joint's transform.
struct JointEntry {
    char name[0x20];  // offset 0x0
    ValMatrix mtx;    // offset 0x20
};

// One of a ModelInfo's extras (modelinfo.h), when its tag is 'MRJT'.
struct JointChunk {
    u32 tag;                // offset 0x0, 'MRJT'
    u32 unk4;               // offset 0x4
    int count;              // offset 0x8
    JointEntry entries[1];  // offset 0xC
};

#endif
