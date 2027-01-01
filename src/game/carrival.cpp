// Checks whether driver rivalries are enabled. The answer is always no.
// Rival gems never appear above trucks. Each player keeps separate driving settings.
// During truck setup the game looks for a damage record by vehicle number. With rivalries off,
// the truck ignores any record it finds and leaves the recorded damage unchanged.
// Runs but does nothing: race setup asks the game to choose rivals, but rivalries are off
// and the separate list of trucks for rival selection stays empty.
// Unused: given a list of trucks with registered drivers and rivalries switched on, the game would
// compare each driver's ratings of the opponents. Missing ratings would count as zero.
// For each driver the game would pick the first opponent in the list with the lowest rating.
// Only a rating above the cutoff would lead to a proposed pairing. The game would ignore that proposal.
// Talks to: world, carreg, subtask, cartags, carbody, physdriver, aiskill, overlay, racing, setmenu.
#include "game/common.h"
#include "game/carrival.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/racesetup.h"
#include "game/carreg.h"
#include "game/subtask.h"

// RegPair: game/carreg.h.
// Stripped from the game. Its delete[] is why RegTable's weak destructor sits here, at the start of the unit.
void fn_RegTableUser(RegTable* t) { delete[] t; }

// Unused: this separate race setup would hold the trucks to compare for rivalries.
struct RivalRace {
    u8 pad0[0xC];
    // Unused. Rivals stay disabled and no code populates this setup, so AssignRivalCars never pairs drivers.
    RaceSetup setup;  // offset 0xC
    u8 pad404[0x450 - 0x404];
};

u8 lbl_804A2200[0x580];  // never used
RegTable lbl_804A278C;  // never used
RegTable lbl_804A27CC;  // never used
u8 lbl_804A2800[0x16E0];  // never used
RivalRace gRivalRace;
u8 gRivalsEnabled;   // rivals enabled
s32 gRivalRatingThreshold;  // rating threshold
u8 gInterludeOption;

// Always answers no. The game skips rival gems and ignores the separate damage record during truck setup.
int AreRivalsEnabled(void) { return gRivalsEnabled; }

// Runs but does nothing: rivalries are off and the rival truck list is empty.
// Unused: with rivalries on and registered drivers in the list, the game would propose the
// opponent each driver rated lowest, taking the first in a tie. That lowest rating would have to
// exceed the cutoff. The game would ignore the proposed pair.
void AssignRivalCars(void) {
    if (gRivalsEnabled) {
        for (int i = 0; i < gRivalRace.setup.cars.count; i++) {
            RegUser* reg_user = FindCarRegEntry(gRivalRace.setup.cars.defs[i].driver);
            s32 best = -1;
            int bestIdx = -1;
            for (int j = 0; j < gRivalRace.setup.cars.count; j++) {
                if (j == i) {
                    continue;
                }
                s32 id = gRivalRace.setup.cars.defs[j].driver;
                if (best == -1 || GetRegUserRating(reg_user, id) < GetRegUserRating(reg_user, best)) {
                    best = id;
                    bestIdx = j;
                }
            }
            if (best != -1 && GetRegUserRating(reg_user, best) > gRivalRatingThreshold) {
                SetCarRival(bestIdx, i);
            }
        }
    }
}
