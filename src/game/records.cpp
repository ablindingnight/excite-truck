// Checks whether to show an extra pair of scores on the racing display. The answer is always no.
// The racing display can make this check in single-player Excite Race and during Tutorial tasks.
// It skips the check while the crash camera circles the truck. Versus and the Gate, Ring and Crush
// Challenges skip the check altogether.
// Unused: the panel would show the viewed truck's score from each of the first two rows of a table
// the game never supplies. Each row would compare eight trucks. A tie for the highest score would
// count as best, but the panel would show both numbers without marking either as best.
// Talks to: racing, overlay, amaster, betarace.
#include "game/common.h"
#include "game/records.h"
#include "game/moduletag.h"

struct Records {
    u8 pad0[0x1514];
    // Unused: each row would hold a score for each of eight trucks.
    s32 score[1][8];  // offset 0x1514
    s32 GetScore(int i, int level, u8* best);
};

u8 gShowScore;
Records* gRecords;

// Unused: the game would return the requested truck's score from one row.
// If asked to check for first place, it would count a tie for highest as first.
// Only a higher score in the same row would rule out first place.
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

// Unused: the game would look up one truck's score and, if asked, check whether the score
// was highest in that row. The game never supplies the score table.
s32 CheckIfScoreIsBest(int i, int level, u8* best) {
    return gRecords->GetScore(i, level, best);
}

// Always answers no when the racing display asks whether to show the extra score panel.
int IsScoreShown(void) { return gShowScore; }

// Unused: the panel would request the viewed truck's score once for the first row and once
// for the second row. Both requests would also ask whether the score was best in that row.
s32 RecordsGetScore(int i, int level, u8* best) { return CheckIfScoreIsBest(i, level, best); }
