// Best-score records: a per-level table of 8 scores and the lookup that also reports whether a slot
// holds the level's best. The table pointer and flag are never set by any other unit.
// Called by: racing.
#include "game/common.h"
#include "game/records.h"
#include "game/moduletag.h"

struct Records {
    u8 pad0[0x1514];
    // Unused (gRecords stays null): 8 scores per level.
    s32 score[1][8];  // offset 0x1514
    s32 GetScore(int i, int level, u8* best);
};

u8 gShowScore;
Records* gRecords;

// Returns score[level][i]. When best is not null it is set to 1, or to 0 if any of the 8 scores of that level is higher
// than score[level][i]. Reached through RecordsGetScore.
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

// Unused score lookup. The display flag stays clear and gRecords stays null. Ties would count as best.
s32 CheckIfScoreIsBest(int i, int level, u8* best) {
    return gRecords->GetScore(i, level, best);
}

// Returns the score display flag, which stays clear and keeps the racing overlay's score panel hidden.
int IsScoreShown(void) { return gShowScore; }

// The unused panel would read the view's score at levels 0 and 1. Ties for highest among eight count as best.
s32 RecordsGetScore(int i, int level, u8* best) { return CheckIfScoreIsBest(i, level, best); }
