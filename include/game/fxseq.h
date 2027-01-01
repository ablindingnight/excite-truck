#ifndef GAME_FXSEQ_H
#define GAME_FXSEQ_H
// Fire and sparks call Load, but both get NULL (empty expseq.val). See fxseq.cpp for the unused playback path.
// FXSequence is the game's own name (its allocation tag string).
#include "game/common.h"

class FXSeqNode;

// The explosion sequence plays each effect at its own time and position offset.
class FXSequence {
public:
    static FXSequence* Load(const char* name);
    f32 GetLength(void);
    void Free(void);
    int Play(f32 t, const ValVec3* pos);

    // Never built: expseq.val ships with no entries. Play would visit each node in its time range, ends included.
    FXSeqNode* nodes;  // offset 0x0
    // Counts seq children for playback and length. The US expseq.val has none, so Load creates no sequence.
    int count;         // offset 0x4
    // Unused playback cutoff. Play would return false at this time, but expseq.val contains no sequence nodes.
    f32 length;        // offset 0x8
};

#endif
