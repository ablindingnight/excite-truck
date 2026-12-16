#ifndef GAME_GMAT_H
#define GAME_GMAT_H
#include "game/common.h"

struct GMat;
struct FanCell;

// The output index batch; the input cell has the separate FanCell layout.
struct GBatch {
    u16* idx;
    u16 used;
    u16 count;
    void Add(u16 v) {
        if (used < count) {
            idx[used++] = v;
        }
    }
};

extern "C" {
GMat* FindGMatByName(const char* name);
s32 GetGMatLayerSurface(GMat* material, int layer, int offroad);
}

#endif
