// A model file's joint records ('MRJT' chunk), read by joint and obstacles.
#ifndef GAME_JOINTDATA_H
#define GAME_JOINTDATA_H

#include "game/common.h"
#include "game/modelinfo.h"
#include "game/math_types.h"

// One joint record in a model's MRJT chunk: "name model" and the joint's transform.
struct JointEntry {
    // A lookup containing a space can match the full name. FindJointByName treats the second word as a model name.
    char name[0x20];  // offset 0x0
    // MRJT matrix can be returned by address or copied as the joint base. Obstacles also use its position as a corner.
    ValMatrix mtx;    // offset 0x20
};

// A ModelInfo's extra (modelinfo.h) whose tag is 'MRJT': n joint records.
struct JointChunk : MExtra {
    // Joint records in the model's MRJT chunk. The chunk count bounds lookup and each record carries its matrix.
    JointEntry entries[1];  // offset 0xC
};

#endif
