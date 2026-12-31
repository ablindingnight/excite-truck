// Car rivals: when enabled, each racing car looks through the other cars of the current race and picks
// the one it rates lowest in its registry map; past a threshold the pair is reported (to a hook that is
// empty in the shipped game). The unit's other data is unreferenced here (its users were stripped).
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

// One car of the race setup (8 of them from 0x20): world.cpp's CarDef (0x78), not the 0x25F8 car of
// carelem/cargear.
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

// Always false. Rival tags stay off and cars discard the saved state block found during setup.
int AreRivalsEnabled(void) { return gRivalsEnabled; }

// With gRivalsEnabled, finds for each car of gRivalRace.setup the other car whose driver its driver's reg entry
// rates lowest, and passes the pair to SetCarRival (empty) when that rating is above gRivalRatingThreshold.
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
