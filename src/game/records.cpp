// Best-score records: a per-level table of 8 scores and the lookup that also reports whether a slot
// holds the level's best. The table pointer and flag are never set by any other unit.
// Called by: racing. Names are guesses.
#include "game/common.h"
#include "game/records.h"
#include "game/moduletag.h"

struct Records {
    u8 pad0[0x1514];
    s32 score[1][8];  // offset 0x1514
    s32 GetScore(int i, int level, u8* best);  // Name unproven
};

u8 gShowScore;
Records* gRecords;

extern "C" {

inline s32 Records::GetScore(int i, int level, u8* best) {
    if (best) {
        *best = 1;
    }
    if (best) {
        *best = 1;
        for (int k = 0; k < 8; k++) {
            if (score[level][k] > score[level][i]) {
                *best = 0;
            }
        }
    }
    return score[level][i];
}

s32 CheckIfScoreIsBest(int i, int level, u8* best) {
    return gRecords->GetScore(i, level, best);
}

int IsScoreShown(void) { return gShowScore; }

s32 RecordsGetScore(int i, int level, u8* best) { return CheckIfScoreIsBest(i, level, best); }

}  // extern "C"
