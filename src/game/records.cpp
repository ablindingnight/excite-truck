// Best-score records (0x80144E38-0x80144F40): a per-level table of 8 scores and the lookup that also
// reports whether a slot holds the level's best. The table pointer and flag are never set by any other
// unit. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"

struct Records {
    u8 pad0[0x1514];
    s32 score[1][8];  // offset 0x1514
};

u8 gShowScore;
Records* gRecords;

extern "C" {

static inline s32 ScoreIsBest(u8* best, int level, int i) {
    Records* r = gRecords;
    if (best) {
        *best = 1;
    }
    if (best) {
        int k;
        *best = 1;
        for (k = 0; k < 8; k++) {
            if (r->score[level][k] > r->score[level][i]) {
                *best = 0;
            }
        }
    }
    return r->score[level][i];
}

s32 CheckIfScoreIsBest(int i, int level, u8* best) {
    return ScoreIsBest(best, level, i);
}

int IsScoreShown(void) { return gShowScore; }

s32 RecordsGetScore(int i, int level, u8* best) { return CheckIfScoreIsBest(i, level, best); }

}  // extern "C"
