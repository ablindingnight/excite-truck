// A model file's joint records ('MRJT' chunk), read by joint and obstacles. Names are guesses.
#ifndef GAME_JOINTDATA_H
#define GAME_JOINTDATA_H

#include "game/common.h"
#include "game/modelinfo.h"
#include "game/math_types.h"

// One joint record in a model's MRJT chunk: "name model" and the joint's transform.
struct JointEntry {
    char name[0x20];  // offset 0x0
    ValMatrix mtx;    // offset 0x20
};

// A ModelInfo's extra (modelinfo.h) whose tag is 'MRJT': n joint records.
struct JointChunk : MExtra {
    JointEntry entries[1];  // offset 0xC
};

#endif
